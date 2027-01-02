#include "test_file_support.hpp"
#include "test_m3_common.hpp"

#include <ct/battle/battle_session.hpp>
#include <ct/campaign/campaign_session.hpp>
#include <ct/content/battle_definition.hpp>
#include <ct/content/composition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/presentation/presentation.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using test_support::copy_tree;
using test_support::read_text;
using test_support::replace_once;
using test_support::TemporaryDirectory;
using test_support::write_text;

namespace
{

using ct::battle::BattleCampaignState;
using ct::battle::BattleLifecycle;
using ct::battle::BattleLimits;
using ct::battle::BattleObservation;
using ct::battle::BattleOptions;
using ct::battle::BattleOutcome;
using ct::battle::BattleParticipantInfo;
using ct::battle::BattleSession;
using ct::battle::FieldBattleHandover;
using ct::campaign::CampaignLifecycle;
using ct::campaign::CampaignOptions;
using ct::campaign::CampaignSession;
using ct::content::ContentId;
using ct::content::ContentOperation;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::PackageCatalog;
using ct::content::PackageDependency;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::scripting::CapabilityGrant;
using ct::scripting::RuleHookLimits;

constexpr std::string_view kCtRoot = CT_M8_CT_ROOT;
constexpr std::string_view kCivicRoot = CT_M8_CIVIC_ROOT;
constexpr std::string_view kPresentationRoot = CT_M7_CAMPAIGN_ROOT;
constexpr std::string_view kCtCampaign = "battle.ct:campaign.definition/skirmish";
constexpr std::string_view kCtProvider = "battle.ct:battle.profile/ct_compat";
constexpr std::string_view kCtEncounter = "battle.ct:battle.encounter/skirmish";
constexpr std::string_view kCtScript = "battle.ct:script.definition/rules";
constexpr std::string_view kCivicCampaign = "battle.civic:campaign.definition/council";
constexpr std::string_view kCivicProvider = "battle.civic:battle.profile/civic_round";
constexpr std::string_view kCivicEncounter = "battle.civic:battle.encounter/council";
constexpr std::string_view kCivicScript = "battle.civic:script.definition/rules";

Status parse_id(std::string_view text, ContentId& out)
{
  return ContentId::parse(text, out);
}

Status load_content(const std::filesystem::path& root, std::string_view campaign_text,
                    std::shared_ptr<const ResolvedContent>& resolved, ct::content_io::AuthoredContentSet& set)
{
  Status status = ct::content_io::ingest_authored_content_directory(root, set);
  if (!status)
    return status;
  ContentId campaign;
  status = parse_id(campaign_text, campaign);
  if (!status)
    return status;
  return ct::content_io::resolve_authored_campaign(set.catalog, campaign, resolved);
}

BattleOptions battle_options(const ct::content_io::AuthoredContentSet& set, std::string_view script_text,
                             bool trace = false)
{
  BattleOptions options;
  options.seed = 7;
  options.enable_trace = trace;
  options.script_sources = set.script_sources;
  ContentId script;
  (void)parse_id(script_text, script);
  options.script_grants.push_back(CapabilityGrant{script, {"rules.hook"}});
  return options;
}

Status create_battle(const std::shared_ptr<const ResolvedContent>& resolved,
                     const ct::content_io::AuthoredContentSet& set, std::string_view provider_text,
                     std::string_view encounter_text, std::string_view script_text, std::unique_ptr<BattleSession>& out,
                     BattleOptions* options_override = nullptr)
{
  ContentId provider;
  ContentId encounter;
  Status status = parse_id(provider_text, provider);
  if (!status)
    return status;
  status = parse_id(encounter_text, encounter);
  if (!status)
    return status;
  BattleOptions options = options_override != nullptr ? *options_override : battle_options(set, script_text);
  return BattleSession::create(resolved, provider, encounter, std::move(options), out);
}

const BattleParticipantInfo* find_slot(const std::vector<BattleParticipantInfo>& participants, std::string_view slot)
{
  for (const auto& participant : participants)
    if (participant.slot == slot)
      return &participant;
  return nullptr;
}

std::optional<std::int64_t> attribute_value(const BattleParticipantInfo& participant, std::string_view local_name)
{
  for (const auto& attribute : participant.attributes)
    if (attribute.id.local_name().value() == local_name)
      return attribute.value;
  return std::nullopt;
}

bool drive_manual(BattleSession& session, std::size_t max_ticks)
{
  for (std::size_t step = 0; step < max_ticks && session.lifecycle() == BattleLifecycle::active; ++step)
  {
    const auto participants = session.participants();
    for (const auto& participant : participants)
    {
      if (!participant.alive || participant.controller != ct::content::BattleController::manual ||
          participant.action_pending)
        continue;
      for (const auto& action : participant.actions)
        if (session.submit_action(participant.handle, action))
          break;
    }
    if (auto status = session.advance_tick(); !status.is_ok())
      return false;
  }
  return session.lifecycle() == BattleLifecycle::completed;
}

bool has_observation(const BattleSession& session, std::string_view kind, std::string_view subject = {})
{
  for (const auto& observation : session.observations())
    if (observation.kind == kind && (subject.empty() || observation.subject == subject))
      return true;
  return false;
}

std::filesystem::path copy_ct_root(const TemporaryDirectory& temp)
{
  copy_tree(std::filesystem::path(kCtRoot), temp.path);
  return temp.path;
}

bool test_ct_profile_lifecycle_ownership_and_actions()
{
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(std::filesystem::path(kCtRoot), kCtCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, session));
  TEST_CHECK(session->lifecycle() == BattleLifecycle::active);
  TEST_CHECK(session->provider_id().canonical() == kCtProvider);
  TEST_CHECK(session->provider_version() == 1u);
  TEST_CHECK(session->provider_tag() == "ct_like");
  TEST_CHECK(session->participant_count() == 4u);
  TEST_CHECK(session->profile().player_team == "party");
  const auto initial = session->participants();
  const BattleParticipantInfo* hero = find_slot(initial, "hero");
  TEST_CHECK(hero != nullptr);
  TEST_CHECK(hero->handle.valid());
  TEST_CHECK(hero->attributes.size() == 6u);
  TEST_CHECK(attribute_value(*hero, "hp") == std::optional<std::int64_t>(40));
  TEST_CHECK(attribute_value(*hero, "mp") == std::optional<std::int64_t>(36));
  TEST_CHECK(hero->equipment.size() == 1u);
  TEST_CHECK(hero->actions.size() == 3u);
  const BattleParticipantInfo* healer = find_slot(initial, "healer");
  TEST_CHECK(healer != nullptr);
  const BattleParticipantInfo* imp = find_slot(initial, "imp1");
  TEST_CHECK(imp != nullptr);
  const BattleParticipantInfo* imp2 = find_slot(initial, "imp2");
  TEST_CHECK(imp2 != nullptr);
  for (const auto& attribute : hero->attributes)
    TEST_CHECK(attribute.value >= 0);
  TEST_CHECK(imp->controller == ct::content::BattleController::enemy);

  // Foreign and invalid handles are rejected by the session's entity ownership check.
  std::unique_ptr<BattleSession> other;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, other));
  const auto other_participants = other->participants();
  ContentId strike;
  TEST_OK(parse_id("battle.ct:battle.action/strike", strike));
  TEST_ERROR(session->submit_action(other_participants.front().handle, strike), ErrorCategory::validation,
             "battle.invalid_participant");
  TEST_ERROR(session->submit_action(ct::sim::EntityId{}, strike), ErrorCategory::validation,
             "battle.invalid_participant");
  TEST_ERROR(session->submit_action(imp->handle, strike), ErrorCategory::refused, "battle.invalid_decision");
  TEST_ERROR(session->cancel_action(hero->handle), ErrorCategory::validation, "battle.no_pending_action");

  // Pending ownership and cancellation.
  TEST_OK(session->submit_action(hero->handle, strike));
  auto pending_view = session->participant(hero->handle);
  TEST_CHECK(pending_view.has_value() && pending_view->action_pending);
  TEST_CHECK(pending_view->pending_action == std::optional<ContentId>(strike));
  TEST_ERROR(session->submit_action(hero->handle, strike), ErrorCategory::validation, "battle.action_already_pending");
  TEST_OK(session->cancel_action(hero->handle));
  TEST_CHECK(!session->participant(hero->handle)->action_pending);
  TEST_CHECK(session->tick() == 0u);

  // Equipment eligibility and derived effects are native validated mutations.
  ContentId vest;
  TEST_OK(parse_id("battle.ct:battle.equipment/vest", vest));
  TEST_ERROR(session->equip(imp->handle, vest), ErrorCategory::validation, "battle.ineligible_equipment");
  TEST_OK(session->equip(hero->handle, vest));
  auto equipped = session->participant(hero->handle);
  TEST_CHECK(equipped->equipment.size() == 2u);

  // Movement policy acceptance, refusal and bounded plane overflow.
  TEST_OK(session->request_move(hero->handle, 1, 1));
  TEST_ERROR(session->request_move(hero->handle, 3, 0), ErrorCategory::refused, "battle.movement_refused");
  TEST_ERROR(session->request_move(hero->handle, 1000000, 0), ErrorCategory::validation, "battle.invalid_movement");
  const auto moved = session->participant(hero->handle);
  TEST_CHECK(moved->x == 1 && moved->y == 1);

  // Venom applies a periodic status with deterministic expiry and damage.
  ContentId venom;
  ContentId mend;
  TEST_OK(parse_id("battle.ct:battle.action/venom", venom));
  TEST_OK(parse_id("battle.ct:battle.action/mend", mend));
  TEST_OK(session->submit_action(healer->handle, venom, imp2->handle));
  bool applied = false;
  bool expired = false;
  for (std::size_t step = 0; step < 60 && session->lifecycle() == BattleLifecycle::active; ++step)
  {
    for (const auto& participant : session->participants())
      if (participant.alive && participant.controller == ct::content::BattleController::manual &&
          !participant.action_pending && participant.slot != "healer")
        (void)session->submit_action(participant.handle, mend, participant.handle);
    if (auto status = session->advance_tick(); !status.is_ok())
    {
      TEST_CHECK(status.is_ok());
      break;
    }
    const auto view = session->participant(imp2->handle);
    if (view.has_value() && !view->statuses.empty())
      applied = true;
    if (has_observation(*session, "battle.status_expired", "imp2"))
      expired = true;
    if (applied && expired)
      break;
  }
  TEST_CHECK(applied);
  TEST_CHECK(expired);
  TEST_CHECK(has_observation(*session, "battle.resource_changed", "imp2"));
  TEST_CHECK(has_observation(*session, "battle.target_selected", "healer"));
  TEST_CHECK(session->hook_stats().capabilities ==
             ct::scripting::capability_bit(ct::scripting::Capability::rules_hook));
  TEST_CHECK(session->hook_stats().invocations > 0u);
  TEST_CHECK(session->hook_stats().vm_memory_bytes > 0u);

  // Complete battle deterministically and verify terminal action refusal.
  TEST_CHECK(drive_manual(*session, 100));
  TEST_CHECK(session->lifecycle() == BattleLifecycle::completed);
  TEST_CHECK(session->outcome().has_value());
  TEST_CHECK(session->outcome()->outcome == "victory");
  TEST_CHECK(session->outcome()->success);
  TEST_CHECK(session->outcome()->battle_token.rfind("bt-7-", 0) == 0u);
  TEST_CHECK(session->outcome()->rewards.size() == 2u);
  TEST_CHECK(session->outcome()->rewards[0].token == "xp");
  TEST_CHECK(session->outcome()->rewards[0].amount == 10);
  TEST_CHECK(session->outcome()->rewards[1].token == "gold");
  TEST_CHECK(session->outcome()->rewards[1].amount == 5);
  TEST_CHECK(session->outcome()->consequences.size() == 1u);
  TEST_CHECK(session->outcome()->consequences[0].token == "cleared");
  TEST_CHECK(session->outcome()->consequences[0].value);
  TEST_CHECK(session->outcome()->progression.size() == 2u);
  TEST_ERROR(session->advance_tick(), ErrorCategory::refused, "battle.not_active");
  TEST_ERROR(session->submit_action(hero->handle, strike), ErrorCategory::refused, "battle.not_active");
  TEST_CHECK(has_observation(*session, "battle.completed", "victory"));
  TEST_CHECK(has_observation(*session, "battle.rng_draw"));
  TEST_CHECK(has_observation(*session, "battle.reward", "xp"));
  TEST_CHECK(has_observation(*session, "battle.consequence", "cleared"));

  // Independent session with same seed is isolated and produces identical semantic output.
  TEST_CHECK(drive_manual(*other, 100));
  std::unique_ptr<BattleSession> repeat;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, repeat));
  TEST_CHECK(drive_manual(*repeat, 100));
  TEST_CHECK(repeat->semantic_fingerprint() == other->semantic_fingerprint());
  TEST_CHECK(repeat->semantic_text() == other->semantic_text());
  TEST_CHECK(repeat->outcome() == other->outcome());
  TEST_CHECK(other->semantic_text() != session->semantic_text());
  return true;
}

bool test_trace_invariance_and_rng_isolation()
{
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(std::filesystem::path(kCtRoot), kCtCampaign, resolved, set));
  std::unique_ptr<BattleSession> plain;
  std::unique_ptr<BattleSession> traced;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, plain));
  BattleOptions traced_options = battle_options(set, kCtScript, true);
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, traced, &traced_options));
  std::unique_ptr<BattleSession> different_seed;
  BattleOptions other_options = battle_options(set, kCtScript, false);
  other_options.seed = 8;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, different_seed, &other_options));
  TEST_CHECK(drive_manual(*plain, 100));
  TEST_CHECK(drive_manual(*traced, 100));
  TEST_CHECK(drive_manual(*different_seed, 100));
  TEST_CHECK(plain->semantic_text() == traced->semantic_text());
  TEST_CHECK(plain->semantic_fingerprint() == traced->semantic_fingerprint());
  TEST_CHECK(plain->outcome() == traced->outcome());
  TEST_CHECK(different_seed->outcome()->battle_token != plain->outcome()->battle_token);
  TEST_CHECK(plain->simulation().current_tick() == traced->simulation().current_tick());
  const auto trace_enabled = plain->configure_trace(true, 32);
  TEST_OK(trace_enabled);
  TEST_CHECK(drive_manual(*plain, 100));
  TEST_CHECK(plain->semantic_fingerprint() == traced->semantic_fingerprint());
  // Battle RNG stream is named and isolated from campaign-level stream names.
  bool has_battle_stream = false;
  for (const auto& stream : plain->simulation().rng().capture())
    if (stream.name == "battle")
      has_battle_stream = true;
  TEST_CHECK(has_battle_stream);
  TEST_CHECK(plain->simulation().rng().stream_count() == 1u);
  return true;
}

bool test_civic_profile_materially_different()
{
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(std::filesystem::path(kCivicRoot), kCivicCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(create_battle(resolved, set, kCivicProvider, kCivicEncounter, kCivicScript, session));
  TEST_CHECK(session->provider_tag() == "civic_round");
  TEST_CHECK(session->profile().scheduling == ct::content::BattleScheduling::round);
  TEST_CHECK(session->participant_count() == 5u);
  const auto participants = session->participants();
  TEST_CHECK(attribute_value(participants.front(), "vitality").has_value());
  for (const auto& attribute : participants.front().attributes)
    TEST_CHECK(attribute.id.local_name().value() != "hp");
  TEST_CHECK(session->round() == 0u);
  const BattleParticipantInfo* speaker = find_slot(participants, "speaker");
  const BattleParticipantInfo* heckler2 = find_slot(participants, "heckler2");
  TEST_CHECK(speaker != nullptr && heckler2 != nullptr);
  ContentId sabotage;
  TEST_OK(parse_id("battle.civic:battle.action/sabotage", sabotage));
  TEST_OK(session->submit_action(speaker->handle, sabotage, heckler2->handle));
  TEST_CHECK(drive_manual(*session, 40));
  TEST_CHECK(session->lifecycle() == BattleLifecycle::completed);
  TEST_CHECK(session->outcome()->outcome == "passed");
  TEST_CHECK(session->outcome()->success);
  TEST_CHECK(session->round() >= 1u);
  TEST_CHECK(session->outcome()->rewards.size() == 1u);
  TEST_CHECK(session->outcome()->rewards[0].amount == 63);
  TEST_CHECK(session->outcome()->consequences[0].token == "motion");
  TEST_CHECK(session->outcome()->progression.size() == 3u);
  TEST_CHECK(has_observation(*session, "battle.round"));
  TEST_CHECK(has_observation(*session, "battle.status_changed"));
  TEST_CHECK(has_observation(*session, "battle.status_expired"));
  TEST_CHECK(has_observation(*session, "battle.rng_draw"));
  TEST_CHECK(session->outcome()->battle_token.rfind("bt-7-", 0) == 0u);
  TEST_CHECK(session->semantic_fingerprint() != 0u);
  return true;
}

bool test_failures_security_and_resource_budgets()
{
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(std::filesystem::path(kCtRoot), kCtCampaign, resolved, set));
  ContentId provider;
  ContentId encounter;
  ContentId missing;
  TEST_OK(parse_id(kCtProvider, provider));
  TEST_OK(parse_id(kCtEncounter, encounter));
  TEST_OK(parse_id("battle.ct:battle.profile/missing", missing));
  std::unique_ptr<BattleSession> session;
  BattleOptions options = battle_options(set, kCtScript);
  TEST_ERROR(BattleSession::create(resolved, missing, encounter, options, session), ErrorCategory::validation,
             "battle.provider_missing");
  TEST_CHECK(session == nullptr);

  BattleOptions no_grant = battle_options(set, kCtScript);
  no_grant.script_grants.clear();
  TEST_ERROR(BattleSession::create(resolved, provider, encounter, no_grant, session), ErrorCategory::validation,
             "script.missing_capability");

  BattleOptions low_participants = battle_options(set, kCtScript);
  low_participants.limits.max_participants = 2;
  TEST_ERROR(BattleSession::create(resolved, provider, encounter, low_participants, session),
             ErrorCategory::resource_exhausted, "battle.limit_exceeded");

  BattleOptions low_hooks = battle_options(set, kCtScript);
  low_hooks.hook_limits.max_hook_calls = 2;
  Status hook_status = BattleSession::create(resolved, provider, encounter, low_hooks, session);
  TEST_CHECK(!hook_status.is_ok());
  TEST_CHECK(hook_status.diagnostics().front().code == "script.hook_call_budget_exhausted");
  TEST_CHECK(hook_status.diagnostics().front().category == ErrorCategory::resource_exhausted);
  BattleOptions low_tick_hooks = battle_options(set, kCtScript);
  low_tick_hooks.limits.max_hook_calls_per_tick = 2;
  TEST_ERROR(BattleSession::create(resolved, provider, encounter, low_tick_hooks, session),
             ErrorCategory::resource_exhausted, "battle.hook_call_limit_exceeded");

  TEST_OK(BattleSession::create(resolved, provider, encounter, options, session));
  BattleOptions low_pending = battle_options(set, kCtScript);
  low_pending.limits.max_pending_actions = 1;
  std::unique_ptr<BattleSession> pending_session;
  TEST_OK(BattleSession::create(resolved, provider, encounter, low_pending, pending_session));
  const auto participants = pending_session->participants();
  ContentId strike;
  TEST_OK(parse_id("battle.ct:battle.action/strike", strike));
  TEST_OK(pending_session->submit_action(participants[0].handle, strike));
  TEST_ERROR(pending_session->submit_action(participants[1].handle, strike), ErrorCategory::resource_exhausted,
             "battle.limit_exceeded");

  // Invalid target preconditions leave state unchanged.
  const auto session_participants = session->participants();
  TEST_ERROR(session->submit_action(session_participants[0].handle, strike, session_participants[0].handle),
             ErrorCategory::validation, "battle.invalid_target");
  TEST_ERROR(session->submit_action(session_participants[0].handle, strike, ct::sim::EntityId{}),
             ErrorCategory::validation, "battle.invalid_target");

  // Script runtime failure and malformed authored hook binding are rejected explicitly.
  auto broken_options = options;
  for (auto& source : broken_options.script_sources)
    if (source.path == "scripts/rules.luau")
      source.text =
        replace_once(source.text, "function resolve_action(input)", "function resolve_action(input) error(\"boom\")");
  std::unique_ptr<BattleSession> broken_session;
  Status broken = BattleSession::create(resolved, provider, encounter, broken_options, broken_session);
  if (!broken.is_ok())
  {
    TEST_CHECK(broken.diagnostics().front().code.rfind("script.", 0) == 0u);
  }
  else
  {
    auto broken_participants = broken_session->participants();
    TEST_OK(broken_session->submit_action(broken_participants[0].handle, strike, broken_participants[2].handle));
    bool failed = false;
    for (std::size_t step = 0; step < 30 && !failed; ++step)
    {
      broken = broken_session->advance_tick();
      if (!broken.is_ok())
      {
        failed = true;
        TEST_CHECK(broken.diagnostics().front().code.rfind("script.", 0) == 0u);
      }
    }
    TEST_CHECK(failed);
  }

  // Consolidated pure-rule sandbox keeps restricted globals and RNG unavailable.
  {
    auto sandbox_options = options;
    const std::string probe =
      "if os ~= nil or debug ~= nil or print ~= nil or load ~= nil or loadstring ~= nil or dofile ~= nil or "
      "loadfile ~= nil or require ~= nil or collectgarbage ~= nil or getfenv ~= nil or setfenv ~= nil or "
      "newproxy ~= nil or module ~= nil then error(\"sandbox global leaked\") end\n"
      "if math.random ~= nil or math.randomseed ~= nil or math.noise ~= nil then error(\"rng leaked\") end\n"
      "if host ~= nil then error(\"host table leaked\") end\n";
    bool patched = false;
    for (auto& source : sandbox_options.script_sources)
      if (source.path == "scripts/rules.luau")
      {
        source.text = probe + source.text;
        patched = true;
      }
    TEST_CHECK(patched);
    std::unique_ptr<BattleSession> sandbox_session;
    TEST_OK(BattleSession::create(resolved, provider, encounter, sandbox_options, sandbox_session));
    TEST_CHECK(sandbox_session != nullptr);
  }
  {
    BattleOptions low_memory = battle_options(set, kCtScript);
    low_memory.hook_limits.execution.max_memory_bytes = 4096;
    std::unique_ptr<BattleSession> memory_session;
    TEST_ERROR(BattleSession::create(resolved, provider, encounter, low_memory, memory_session),
               ErrorCategory::resource_exhausted, "script.memory_budget_exhausted");
  }

  TemporaryDirectory bad_temp("ct_m8_battle", "bad_hook");
  copy_tree(std::filesystem::path(kCtRoot), bad_temp.path);
  std::filesystem::path pkg_path = bad_temp.path / "battle_ct_slice.ctpkg";
  const std::string bad_pkg =
    replace_once(read_text(pkg_path), "hook reward_calculate reward_calculate", "hook reward_calculate missing_fn");
  TEST_CHECK(!bad_pkg.empty());
  write_text(pkg_path, bad_pkg);
  ct::content_io::AuthoredContentSet bad_set;
  std::shared_ptr<const ResolvedContent> bad_resolved;
  Status content_status = load_content(bad_temp.path, kCtCampaign, bad_resolved, bad_set);
  TEST_OK(content_status);
  std::unique_ptr<BattleSession> bad_session;
  TEST_ERROR(create_battle(bad_resolved, bad_set, kCtProvider, kCtEncounter, kCtScript, bad_session),
             ErrorCategory::validation, "battle.hook_function_missing");

  // Authored party active-member policy is enforced at battle activation.
  TemporaryDirectory party_temp("ct_m8_battle", "party_limit");
  copy_tree(std::filesystem::path(kCtRoot), party_temp.path);
  std::filesystem::path party_pkg_path = party_temp.path / "battle_ct_slice.ctpkg";
  const std::string party_pkg = replace_once(read_text(party_pkg_path), "party_max_active 3", "party_max_active 1");
  TEST_CHECK(!party_pkg.empty());
  write_text(party_pkg_path, party_pkg);
  ct::content_io::AuthoredContentSet party_set;
  std::shared_ptr<const ResolvedContent> party_resolved;
  TEST_OK(load_content(party_temp.path, kCtCampaign, party_resolved, party_set));
  std::unique_ptr<BattleSession> party_session;
  TEST_ERROR(create_battle(party_resolved, party_set, kCtProvider, kCtEncounter, kCtScript, party_session),
             ErrorCategory::validation, "battle.party_limit_exceeded");

  // Structurally malformed authored definition is rejected during content resolution.
  TemporaryDirectory malformed("ct_m8_battle", "malformed");
  copy_tree(std::filesystem::path(kCtRoot), malformed.path);
  std::filesystem::path malformed_path = malformed.path / "battle_ct_slice.ctpkg";
  const std::string malformed_pkg =
    replace_once(read_text(malformed_path), "range 0 9999\n    initial 40", "range 90 10\n    initial 40");
  TEST_CHECK(!malformed_pkg.empty());
  write_text(malformed_path, malformed_pkg);
  ct::content_io::AuthoredContentSet malformed_set;
  std::shared_ptr<const ResolvedContent> malformed_resolved;
  TEST_CHECK(!load_content(malformed.path, kCtCampaign, malformed_resolved, malformed_set).is_ok());
  return true;
}

bool test_campaign_outcome_duplicate_and_handover()
{
  TemporaryDirectory temp("ct_m8_battle", "handover");
  copy_tree(std::filesystem::path(kCtRoot), temp.path);
  std::filesystem::path pkg_path = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = read_text(pkg_path);
  pkg = replace_once(pkg, "  initial_flag battle.ct:campaign.flag/cleared false\nend",
                     "  initial_flag battle.ct:campaign.flag/cleared false\n  field battle.ct:field.world/arena\nend");
  const std::string world = R"(definition battle.ct:field.world/arena
  label "Arena"
  description "Minimal handover field world."
  start arena 1 1
  leader hero
  map arena_map
    label "Arena map"
    width 5
    height 3
    row "#####"
    row "#...#"
    row "#####"
  end
  place arena
    label "Arena"
    map arena_map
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
end

)";
  pkg = replace_once(pkg, "definition battle.ct:script.definition/rules",
                     world + "definition battle.ct:script.definition/rules");
  pkg = replace_once(pkg, "progression_xp_per_level 100", "progression_xp_per_level 5");
  TEST_CHECK(!pkg.empty());
  write_text(pkg_path, pkg);

  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(temp.path, kCtCampaign, resolved, set));
  CampaignOptions options;
  options.script_sources = set.script_sources;
  ContentId script;
  TEST_OK(parse_id(kCtScript, script));
  options.script_grants.push_back(CapabilityGrant{script, {"rules.hook"}});
  ContentId campaign;
  TEST_OK(parse_id(kCtCampaign, campaign));
  ContentId provider;
  ContentId encounter;
  TEST_OK(parse_id(kCtProvider, provider));
  TEST_OK(parse_id(kCtEncounter, encounter));
  std::unique_ptr<CampaignSession> campaign_session;
  TEST_OK(CampaignSession::create(resolved, campaign, 9, campaign_session, options));
  TEST_CHECK(campaign_session->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(campaign_session->field_runtime() != nullptr);

  FieldBattleHandover handover;
  TEST_OK(campaign_session->begin_battle_handover(provider, encounter, 11, handover));
  TEST_CHECK(campaign_session->battle_handover_active());
  TEST_CHECK(handover.provider.canonical() == kCtProvider);
  TEST_CHECK(handover.encounter.canonical() == kCtEncounter);
  TEST_CHECK(handover.seed == 11u);
  TEST_CHECK(handover.suspended_field_actors >= 1u);
  TEST_ERROR(campaign_session->begin_battle_handover(provider, encounter, 11, handover), ErrorCategory::refused,
             "campaign.battle_active");
  TEST_ERROR(campaign_session->submit_input("anything"), ErrorCategory::refused, "campaign.battle_active");
  TEST_ERROR(campaign_session->advance(), ErrorCategory::refused, "campaign.battle_active");
  TEST_ERROR(campaign_session->prepare_field_move(ct::content::FieldDirection::east), ErrorCategory::refused,
             "campaign.battle_active");
  ct::campaign::CampaignSessionSnapshot snapshot;
  TEST_ERROR(campaign_session->snapshot(snapshot), ErrorCategory::refused, "campaign.battle_active");

  // Run the battle against the same resolved content while field stays suspended.
  BattleOptions battle_opts = battle_options(set, kCtScript);
  battle_opts.seed = 11;
  std::unique_ptr<BattleSession> battle;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, battle, &battle_opts));
  const auto before = campaign_session->field_runtime()->active_place_name();
  TEST_CHECK(drive_manual(*battle, 100));
  TEST_CHECK(battle->lifecycle() == BattleLifecycle::completed);
  TEST_OK(campaign_session->finish_battle_handover(*battle->outcome()));
  TEST_CHECK(!campaign_session->battle_handover_active());
  TEST_CHECK(campaign_session->field_runtime()->active_place_name() == before);
  std::int64_t xp = 0;
  std::int64_t gold = 0;
  ContentId xp_id;
  ContentId gold_id;
  TEST_OK(parse_id("battle.ct:campaign.counter/xp", xp_id));
  TEST_OK(parse_id("battle.ct:campaign.counter/gold", gold_id));
  TEST_OK(campaign_session->counter(xp_id, xp));
  TEST_OK(campaign_session->counter(gold_id, gold));
  TEST_CHECK(xp == 10 && gold == 5);
  TEST_CHECK(campaign_session->battle_campaign_state().applied_outcomes.size() == 1u);
  TEST_CHECK(campaign_session->battle_campaign_state().roster.size() >= 2u);
  bool levelled = false;
  for (const auto& entry : campaign_session->battle_campaign_state().roster)
    if (entry.experience == 10 && entry.level == 3)
      levelled = true;
  TEST_CHECK(levelled);
  TEST_ERROR(campaign_session->apply_battle_outcome(*battle->outcome()), ErrorCategory::refused,
             "campaign.battle_outcome_applied");
  TEST_ERROR(campaign_session->finish_battle_handover(*battle->outcome()), ErrorCategory::refused,
             "campaign.no_battle_handover");
  TEST_OK(campaign_session->advance());
  return true;
}

bool test_content_replacement_and_authored_changes_without_rebuild()
{
  // Explicit typed replacement of a battle profile through the content composition pipeline.
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(std::filesystem::path(kCtRoot), kCtCampaign, resolved, set));
  ContentId provider;
  TEST_OK(parse_id(kCtProvider, provider));
  const auto* base_profile = std::get_if<ct::content::BattleProfileDefinition>(resolved->find(provider));
  TEST_CHECK(base_profile != nullptr);
  ct::content::BattleProfileReplacement replacement;
  replacement.profile = *base_profile;
  TEST_CHECK(!replacement.profile.encounters.empty());
  TEST_CHECK(!replacement.profile.encounters[0].rewards.empty());
  replacement.profile.encounters[0].rewards[0].base = 77;
  ContentPackage patch;
  TEST_OK(ct::content::parse_package_id("battle_ct_override", patch.id));
  TEST_OK(ct::content::PackageVersion::parse("1.0.0", patch.version));
  TEST_OK(ct::content::parse_contributor_id("m8_tests", patch.contributor));
  TEST_OK(ct::content::parse_content_namespace("battle.override", patch.owned_namespaces.emplace_back()));
  ct::content::VersionConstraint constraint;
  TEST_OK(ct::content::parse_version_constraint(">=1.0.0", constraint));
  patch.dependencies.push_back(PackageDependency{set.files.front().package.id, constraint, false});
  patch.operations.push_back(ContentOperation{provider, replacement});
  PackageCatalog catalog = set.catalog;
  TEST_OK(catalog.add(patch));
  ContentProfile profile;
  profile.name = "battle_override_profile";
  profile.packages.push_back(patch.id);
  std::shared_ptr<const ResolvedContent> replaced;
  TEST_OK(ct::content::resolve_content(catalog, profile, replaced));
  TEST_CHECK(replaced != nullptr);
  std::unique_ptr<BattleSession> replaced_session;
  TEST_OK(create_battle(replaced, set, kCtProvider, kCtEncounter, kCtScript, replaced_session));
  TEST_CHECK(drive_manual(*replaced_session, 100));
  TEST_CHECK(replaced_session->outcome()->rewards[0].amount == 77);
  const auto* changed = std::get_if<ct::content::BattleProfileDefinition>(replaced->find(provider));
  TEST_CHECK(changed != nullptr && changed->encounters[0].rewards[0].base == 77);
  const auto* provenance = replaced->provenance(provider);
  TEST_CHECK(provenance != nullptr);
  TEST_CHECK(provenance->history.back().operation == ct::content::CompositionHistoryOperation::replace);

  // Five independent authored changes exercised with the unchanged executable.
  TemporaryDirectory temp("ct_m8_battle", "authored_changes");
  std::filesystem::path root = copy_ct_root(temp);
  std::filesystem::path pkg_path = root / "battle_ct_slice.ctpkg";
  std::string pkg = read_text(pkg_path);
  pkg = replace_once(pkg, "scheduling atb", "scheduling round");
  pkg = replace_once(pkg, "    roll 4\n    move 0 0",
                     "    roll 4\n    status battle.ct:battle.status/poison 5\n    move 0 0");
  pkg = replace_once(pkg, "    attribute battle.ct:battle.attribute/hp 40",
                     "    attribute battle.ct:battle.attribute/hp 41");
  pkg = replace_once(
    pkg, "    attribute battle.ct:battle.attribute/mp 36\n    attribute battle.ct:battle.attribute/attack 12",
    "    attribute battle.ct:battle.attribute/mp 99\n    attribute battle.ct:battle.attribute/attack 12");
  pkg = replace_once(
    pkg, "  character battle.ct:battle.character/hero",
    "  action battle.ct:battle.action/volley\n    label \"Volley\"\n    target all_enemies\n    cost "
    "battle.ct:battle.attribute/mp 1\n    roll 0\n    move 0 0\n  end\n\n  character battle.ct:battle.character/hero");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge\n    action "
                     "battle.ct:battle.action/volley");
  TEST_CHECK(!pkg.empty());
  write_text(pkg_path, pkg);
  std::filesystem::path script_path = root / "scripts" / "rules.luau";
  std::string script = read_text(script_path);
  script = replace_once(
    script, "local amount = math.max(1, input.a_attack - math.floor(input.t_defense / 2) + input.roll - 2)",
    "local amount = math.max(1, input.a_attack - math.floor(input.t_defense / 2) + input.roll + 20)");
  script = replace_once(
    script, "  elseif name == \"venom\" then",
    "  elseif name == \"volley\" then\n    delta(out, input, \"t_\", \"hp\", -3)\n  elseif name == \"venom\" then");
  TEST_CHECK(!script.empty());
  write_text(script_path, script);

  ct::content_io::AuthoredContentSet changed_set;
  std::shared_ptr<const ResolvedContent> changed_resolved;
  TEST_OK(load_content(root, kCtCampaign, changed_resolved, changed_set));
  std::unique_ptr<BattleSession> changed_session;
  TEST_OK(create_battle(changed_resolved, changed_set, kCtProvider, kCtEncounter, kCtScript, changed_session));
  TEST_CHECK(changed_session->profile().scheduling == ct::content::BattleScheduling::round);
  const auto initial = changed_session->participants();
  const BattleParticipantInfo* hero = find_slot(initial, "hero");
  TEST_CHECK(hero != nullptr);
  TEST_CHECK(attribute_value(*hero, "hp") == std::optional<std::int64_t>(41));
  TEST_CHECK(attribute_value(*hero, "mp") == std::optional<std::int64_t>(99));
  // Multi-target all_enemies action resolves against every living opponent.
  ContentId volley;
  TEST_OK(parse_id("battle.ct:battle.action/volley", volley));
  TEST_OK(changed_session->submit_action(hero->handle, volley));
  TEST_OK(changed_session->advance_tick());
  const auto after_volley = changed_session->participants();
  const BattleParticipantInfo* volley_imp1 = find_slot(after_volley, "imp1");
  const BattleParticipantInfo* volley_imp2 = find_slot(after_volley, "imp2");
  TEST_CHECK(volley_imp1 != nullptr && attribute_value(*volley_imp1, "hp") == std::optional<std::int64_t>(21));
  TEST_CHECK(volley_imp2 != nullptr && attribute_value(*volley_imp2, "hp") == std::optional<std::int64_t>(21));
  TEST_CHECK(drive_manual(*changed_session, 40));
  TEST_CHECK(changed_session->lifecycle() == BattleLifecycle::completed);
  TEST_CHECK(changed_session->round() >= 1u);
  TEST_CHECK(has_observation(*changed_session, "battle.status_changed"));
  TEST_CHECK(has_observation(*changed_session, "battle.round"));
  bool saw_poison_five = false;
  for (const auto& observation : changed_session->observations())
    if (observation.kind == "battle.status_changed" && observation.subject.find("imp") != std::string::npos &&
        observation.value == 5)
      saw_poison_five = true;
  TEST_CHECK(saw_poison_five);
  // Higher damage changes both the action outcome and the recorded semantic fingerprint.
  std::unique_ptr<BattleSession> original;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, original));
  TEST_CHECK(drive_manual(*original, 100));
  TEST_CHECK(changed_session->semantic_fingerprint() != original->semantic_fingerprint());

  // Unauthorized script operation (unmediated host RNG) is refused before activation.
  TemporaryDirectory denied("ct_m8_battle", "unauthorized");
  std::filesystem::path denied_root = copy_ct_root(denied);
  std::filesystem::path denied_script_path = denied_root / "scripts" / "rules.luau";
  std::string denied_script = read_text(denied_script_path);
  denied_script = replace_once(denied_script, "function initialize(input)\n  return math.floor(input.a_speed / 2)\nend",
                               "function initialize(input)\n  return host.random(10)\nend");
  TEST_CHECK(!denied_script.empty());
  write_text(denied_script_path, denied_script);
  ct::content_io::AuthoredContentSet denied_set;
  std::shared_ptr<const ResolvedContent> denied_resolved;
  TEST_OK(load_content(denied_root, kCtCampaign, denied_resolved, denied_set));
  std::unique_ptr<BattleSession> denied_session;
  Status denied_status =
    create_battle(denied_resolved, denied_set, kCtProvider, kCtEncounter, kCtScript, denied_session);
  TEST_CHECK(!denied_status.is_ok());
  TEST_CHECK(denied_status.diagnostics().front().code.rfind("script.", 0) == 0u);
  return true;
}

bool test_dynamic_capacity_growth()
{
  TemporaryDirectory temp("ct_m8_battle", "capacity");
  std::filesystem::path root = copy_ct_root(temp);
  std::filesystem::path pkg_path = root / "battle_ct_slice.ctpkg";
  std::string pkg = read_text(pkg_path);
  const std::string original_encounter = R"(    participant hero battle.ct:battle.character/hero party manual 0 0
    participant healer battle.ct:battle.character/healer party manual 1 0
    participant imp1 battle.ct:battle.character/imp hostiles enemy 3 0
    participant imp2 battle.ct:battle.character/imp hostiles enemy 4 1)";
  std::string generated;
  generated += "    participant hero battle.ct:battle.character/hero party manual 0 0\n";
  generated += "    participant healer battle.ct:battle.character/healer party manual 1 0\n";
  for (int index = 0; index < 62; ++index)
  {
    generated += "    participant extra";
    generated += std::to_string(index);
    generated += " battle.ct:battle.character/imp party manual ";
    generated += std::to_string(index % 16);
    generated += " ";
    generated += std::to_string(index / 16);
    generated += "\n";
  }
  generated.pop_back();
  pkg = replace_once(pkg, original_encounter, generated);
  pkg = replace_once(pkg, "party_max_active 3", "party_max_active 64");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    action "
                     "battle.ct:battle.action/lunge");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/mend",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    action "
                     "battle.ct:battle.action/mend");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    slot weapon\n    tag hostile",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    slot "
                     "weapon\n    tag hostile");
  TEST_CHECK(!pkg.empty());
  write_text(pkg_path, pkg);
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(load_content(root, kCtCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(create_battle(resolved, set, kCtProvider, kCtEncounter, kCtScript, session));
  TEST_CHECK(session->participant_count() == 64u);
  const auto participants = session->participants();
  ContentId guard;
  TEST_OK(parse_id("battle.ct:battle.action/guard", guard));
  for (const auto& participant : participants)
    TEST_OK(session->submit_action(participant.handle, guard, participant.handle));
  const auto after = session->participants();
  std::size_t pending = 0;
  for (const auto& participant : after)
    if (participant.action_pending)
      ++pending;
  TEST_CHECK(pending == 64u);
  TEST_CHECK(session->participant_count() == 64u);
  return true;
}

bool test_presentation_provider_invariance()
{
  ct::content_io::AuthoredContentSet battle_set;
  std::shared_ptr<const ResolvedContent> battle_resolved;
  TEST_OK(load_content(std::filesystem::path(kCtRoot), kCtCampaign, battle_resolved, battle_set));

  // Existing accepted presentation slice with a deterministic headless provider.
  ct::content_io::AuthoredContentSet show_set;
  std::shared_ptr<const ResolvedContent> show_resolved;
  TEST_OK(load_content(std::filesystem::path(kPresentationRoot), "presentation.slice:campaign.definition/night_show",
                       show_resolved, show_set));
  ct::presentation::ProviderDeclaration declaration;
  declaration.name = "m8_headless";
  for (const auto& descriptor : ct::presentation::builtin_capabilities())
    declaration.capabilities.push_back(
      ct::presentation::ProviderCapability{descriptor.token, descriptor.token == "modern.high_resolution" ? 2u : 1u});
  declaration.capabilities.push_back(ct::presentation::ProviderCapability{"studio.parallax_boost", 1});
  ct::presentation::HeadlessRecordingProvider provider(declaration, 1024);
  CampaignOptions show_options;
  show_options.script_sources = show_set.script_sources;
  ContentId presenter;
  TEST_OK(parse_id("presentation.slice:script.definition/presenter", presenter));
  show_options.script_grants.push_back(CapabilityGrant{presenter, {"presentation.emit", "time.read"}});
  show_options.presentation_provider = &provider;
  show_options.presentation_locale = "en";
  ContentId show_campaign;
  TEST_OK(parse_id("presentation.slice:campaign.definition/night_show", show_campaign));
  std::unique_ptr<CampaignSession> show;
  TEST_OK(CampaignSession::create(show_resolved, show_campaign, 42, show, show_options));
  TEST_CHECK(show->presentation_session() != nullptr);

  std::unique_ptr<BattleSession> without_presentation;
  std::unique_ptr<BattleSession> with_presentation;
  TEST_OK(create_battle(battle_resolved, battle_set, kCtProvider, kCtEncounter, kCtScript, without_presentation));
  TEST_OK(create_battle(battle_resolved, battle_set, kCtProvider, kCtEncounter, kCtScript, with_presentation));
  TEST_CHECK(drive_manual(*without_presentation, 100));
  // Drive the second battle while mapping and evaluating every semantic observation.
  for (std::size_t step = 0; step < 100 && with_presentation->lifecycle() == BattleLifecycle::active; ++step)
  {
    const auto participants = with_presentation->participants();
    for (const auto& participant : participants)
    {
      if (!participant.alive || participant.controller != ct::content::BattleController::manual ||
          participant.action_pending)
        continue;
      for (const auto& action : participant.actions)
        if (with_presentation->submit_action(participant.handle, action))
          break;
    }
    const std::size_t observation_before = with_presentation->observations().size();
    TEST_OK(with_presentation->advance_tick());
    const auto& observations = with_presentation->observations();
    for (std::size_t index = observation_before; index < observations.size(); ++index)
    {
      ct::presentation::PresentationFrame frame;
      TEST_OK(show->evaluate_battle_presentation(observations[index], with_presentation->tick(), "camp", &frame));
      TEST_CHECK(!frame.display_list.empty());
    }
  }
  TEST_CHECK(with_presentation->lifecycle() == BattleLifecycle::completed);
  TEST_CHECK(without_presentation->semantic_text() == with_presentation->semantic_text());
  TEST_CHECK(without_presentation->semantic_fingerprint() == with_presentation->semantic_fingerprint());
  TEST_CHECK(without_presentation->outcome() == with_presentation->outcome());
  const auto mapped =
    ct::campaign::map_battle_presentation_observation(with_presentation->observations().front(), 3, "camp");
  TEST_CHECK(mapped.logical_tick == 3u);
  TEST_CHECK(mapped.scene_key == "camp");
  TEST_CHECK(mapped.entities.size() == 1u);
  TEST_CHECK(mapped.signals.size() == 1u);
  TEST_CHECK(provider.frames().size() > 0u);
  return true;
}

} // namespace

int main()
{
  if (!test_ct_profile_lifecycle_ownership_and_actions())
    return 1;
  if (!test_trace_invariance_and_rng_isolation())
    return 1;
  if (!test_civic_profile_materially_different())
    return 1;
  if (!test_failures_security_and_resource_budgets())
    return 1;
  if (!test_campaign_outcome_duplicate_and_handover())
    return 1;
  if (!test_content_replacement_and_authored_changes_without_rebuild())
    return 1;
  if (!test_dynamic_capacity_growth())
    return 1;
  if (!test_presentation_provider_invariance())
    return 1;
  std::cout << "m8-battle: all checks passed\n";
  return 0;
}
