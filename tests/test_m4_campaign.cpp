#include "test_m3_common.hpp"

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content_io/authored_content.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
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
using ct::content::ContentPackage;
using ct::content::PackageCatalog;
using ct::content::ResolvedContent;
using ct::core::ErrorCategory;
using ct::core::Status;

constexpr std::string_view kBaseCampaign = "aurora.expedition:campaign.definition/aurora_expedition";
constexpr std::string_view kStormCampaign = "aurora.stormwatch:campaign.definition/storm_watch";

std::filesystem::path demo_root()
{
  return std::filesystem::path(CT_M4_CAMPAIGN_ROOT);
}

ContentId make_id(std::string_view text)
{
  ContentId id;
  const Status status = ContentId::parse(text, id);
  if (!status)
    std::abort();
  return id;
}

std::shared_ptr<const ResolvedContent> load_demo(std::string_view campaign_text)
{
  ct::content_io::AuthoredContentSet set;
  if (auto status = ct::content_io::ingest_authored_content_directory(demo_root(), set); !status)
    std::abort();
  std::shared_ptr<const ResolvedContent> content;
  if (auto status = ct::content_io::resolve_authored_campaign(set.catalog, make_id(campaign_text), content); !status)
    std::abort();
  return content;
}

std::shared_ptr<const ResolvedContent> load_text(std::string_view package_text, std::string_view campaign_text)
{
  ContentPackage package;
  if (auto status = ct::content_io::parse_package_text(package_text, "fixture.ctpkg", package); !status)
    std::abort();
  PackageCatalog catalog;
  if (auto status = catalog.add(package); !status)
    std::abort();
  std::shared_ptr<const ResolvedContent> content;
  if (auto status = ct::content_io::resolve_authored_campaign(catalog, make_id(campaign_text), content); !status)
    std::abort();
  return content;
}

std::unique_ptr<CampaignSession> make_session(const std::shared_ptr<const ResolvedContent>& content,
                                              std::string_view campaign_text, std::uint64_t seed,
                                              CampaignOptions options = {})
{
  std::unique_ptr<CampaignSession> session;
  if (auto status = CampaignSession::create(content, make_id(campaign_text), seed, session, options); !status)
    std::abort();
  return session;
}

bool submit_sequence(CampaignSession& session, std::initializer_list<std::string_view> inputs)
{
  for (const std::string_view input : inputs)
  {
    const Status status = session.submit_input(input);
    if (!status)
    {
      const auto& diagnostic = status.diagnostics().front();
      std::cerr << "FAIL submit_sequence input '" << input << "': " << diagnostic.code << ": " << diagnostic.message
                << '\n';
      return false;
    }
  }
  return true;
}

bool test_bootstrap_validation_and_publication()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);
  const ContentId campaign_id = make_id(kBaseCampaign);

  std::unique_ptr<CampaignSession> empty;
  TEST_ERROR(CampaignSession::create(nullptr, campaign_id, 42, empty), ErrorCategory::validation, "content.missing");
  TEST_CHECK(empty == nullptr);

  ContentId non_campaign_id = make_id("aurora.expedition:campaign.stage/shore");
  TEST_ERROR(CampaignSession::create(base, non_campaign_id, 42, empty), ErrorCategory::validation,
             "content.invalid_identity");
  ContentId missing_id = make_id("aurora.expedition:campaign.definition/missing");
  TEST_ERROR(CampaignSession::create(base, missing_id, 42, empty), ErrorCategory::validation,
             "content.missing_campaign");
  TEST_CHECK(empty == nullptr);

  std::unique_ptr<CampaignSession> session;
  TEST_OK(CampaignSession::create(base, campaign_id, 42, session));
  TEST_CHECK(session != nullptr);
  CampaignSession* const original_pointer = session.get();
  TEST_ERROR(CampaignSession::create(base, missing_id, 7, session), ErrorCategory::validation,
             "content.missing_campaign");
  TEST_CHECK(session.get() == original_pointer);
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::active);

  TEST_CHECK(session->campaign_id() == campaign_id);
  TEST_CHECK(session->resolved_content() == base.get());
  TEST_CHECK(session->content_revision() == base->revision());
  TEST_CHECK(session->seed() == 42u);
  TEST_CHECK(session->current_stage() == make_id("aurora.expedition:campaign.stage/shore"));
  TEST_CHECK(!session->outcome().has_value());
  TEST_CHECK(!session->outcome_success().has_value());
  TEST_CHECK(session->transition_count() == 0u);
  TEST_CHECK(session->simulation().current_tick() == 0u);
  TEST_CHECK(session->entities().alive_count() == 0u);
  std::int64_t supplies = -1;
  TEST_OK(session->counter(make_id("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 1);
  bool rope_ready = true;
  TEST_OK(session->flag(make_id("aurora.expedition:campaign.flag/rope_ready"), rope_ready));
  TEST_CHECK(!rope_ready);
  bool tide_read = true;
  TEST_OK(session->flag(make_id("aurora.expedition:campaign.flag/tide_read"), tide_read));
  TEST_CHECK(!tide_read);

  std::int64_t unchanged_value = 77;
  TEST_ERROR(session->counter(make_id("aurora.expedition:campaign.counter/missing"), unchanged_value),
             ErrorCategory::validation, "campaign.unknown_counter");
  TEST_CHECK(unchanged_value == 77);
  bool unchanged_flag = true;
  TEST_ERROR(session->flag(make_id("aurora.expedition:campaign.flag/missing"), unchanged_flag),
             ErrorCategory::validation, "campaign.unknown_flag");
  TEST_CHECK(unchanged_flag);

  std::shared_ptr<const ResolvedContent> profile_content;
  PackageCatalog catalog;
  ContentPackage base_package;
  std::ifstream stream(demo_root() / "base.ctpkg", std::ios::binary);
  std::string base_text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  TEST_CHECK(!base_text.empty());
  TEST_OK(ct::content_io::parse_package_text(base_text, "base.ctpkg", base_package));
  TEST_OK(catalog.add(base_package));
  ct::content::ContentProfile wrong_profile;
  wrong_profile.name = "another_profile";
  ct::content::PackageId base_package_id;
  TEST_OK(ct::content::parse_package_id("aurora_expedition", base_package_id));
  wrong_profile.packages = {base_package_id};
  TEST_OK(ct::content::resolve_content(catalog, wrong_profile, profile_content));
  std::unique_ptr<CampaignSession> mismatched;
  TEST_ERROR(CampaignSession::create(profile_content, campaign_id, 42, mismatched), ErrorCategory::validation,
             "content.campaign_profile_mismatch");
  TEST_CHECK(mismatched == nullptr);
  return true;
}

bool test_lifecycle_and_restart()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);
  const ContentId campaign_id = make_id(kBaseCampaign);

  auto session = make_session(base, kBaseCampaign, 11);
  TEST_OK(session->pause());
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::paused);
  TEST_CHECK(session->simulation().is_paused());
  const std::uint64_t paused_fingerprint = session->semantic_fingerprint();
  TEST_ERROR(session->submit_input("scout_tide"), ErrorCategory::refused, "campaign.paused");
  TEST_CHECK(session->semantic_fingerprint() == paused_fingerprint);
  TEST_CHECK(session->simulation().current_tick() == 0u);
  TEST_ERROR(session->pause(), ErrorCategory::refused, "campaign.already_paused");
  TEST_OK(session->resume());
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::active);
  TEST_ERROR(session->resume(), ErrorCategory::refused, "campaign.not_paused");

  CampaignSessionSnapshot paused_snapshot;
  TEST_OK(session->pause());
  TEST_OK(session->snapshot(paused_snapshot));
  TEST_CHECK(paused_snapshot.lifecycle == CampaignLifecycle::paused);
  TEST_CHECK(paused_snapshot.simulation.paused);
  TEST_OK(session->resume());

  TEST_OK(session->terminate());
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::terminated);
  TEST_CHECK(session->simulation().is_stopped());
  TEST_ERROR(session->submit_input("scout_tide"), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->pause(), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->resume(), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->terminate(), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->snapshot(paused_snapshot), ErrorCategory::refused, "campaign.terminated");
  TEST_ERROR(session->restore(paused_snapshot), ErrorCategory::refused, "campaign.terminated");
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::terminated);

  auto fresh_after_termination = make_session(base, kBaseCampaign, 11);
  TEST_CHECK(fresh_after_termination->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(fresh_after_termination->current_stage() == make_id("aurora.expedition:campaign.stage/shore"));

  auto completing = make_session(base, kBaseCampaign, 11);
  TEST_CHECK(submit_sequence(*completing, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(completing->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(completing->outcome() == make_id("aurora.expedition:campaign.outcome/dawn_discovery"));
  TEST_CHECK(completing->outcome_success() == std::optional<bool>(true));
  const std::uint64_t completed_fingerprint = completing->semantic_fingerprint();
  const std::uint64_t completed_tick = completing->simulation().current_tick();
  TEST_ERROR(completing->submit_input("raise_beacon"), ErrorCategory::refused, "campaign.completed");
  TEST_ERROR(completing->pause(), ErrorCategory::refused, "campaign.completed");
  TEST_ERROR(completing->resume(), ErrorCategory::refused, "campaign.completed");
  TEST_ERROR(completing->terminate(), ErrorCategory::refused, "campaign.completed");
  TEST_CHECK(completing->semantic_fingerprint() == completed_fingerprint);
  TEST_CHECK(completing->simulation().current_tick() == completed_tick);

  CampaignSessionSnapshot active_snapshot;
  auto restoring = make_session(base, kBaseCampaign, 11);
  TEST_OK(restoring->submit_input("scout_tide"));
  TEST_OK(restoring->snapshot(active_snapshot));
  TEST_OK(restoring->submit_input("gather"));
  TEST_OK(restoring->submit_input("prepare"));
  TEST_OK(restoring->submit_input("climb"));
  TEST_OK(restoring->submit_input("raise_beacon"));
  TEST_CHECK(restoring->lifecycle() == CampaignLifecycle::completed);
  TEST_ERROR(restoring->restore(active_snapshot), ErrorCategory::refused, "campaign.completed");
  CampaignSessionSnapshot completed_snapshot;
  TEST_OK(completing->snapshot(completed_snapshot));
  TEST_CHECK(completed_snapshot.lifecycle == CampaignLifecycle::completed);

  auto target = make_session(base, kBaseCampaign, 11);
  TEST_ERROR(target->restore(completed_snapshot), ErrorCategory::validation, "campaign.invalid_snapshot");
  TEST_CHECK(target->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(target->current_stage() == make_id("aurora.expedition:campaign.stage/shore"));

  auto fresh_after_completion = make_session(base, kBaseCampaign, 11);
  TEST_CHECK(fresh_after_completion->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(fresh_after_completion->transition_count() == 0u);
  TEST_CHECK(fresh_after_completion->current_stage() == make_id("aurora.expedition:campaign.stage/shore"));
  return true;
}

bool test_snapshot_restore_and_validation()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);
  auto session = make_session(base, kBaseCampaign, 5);
  TEST_OK(session->submit_input("scout_tide"));
  TEST_OK(session->submit_input("gather"));
  CampaignSessionSnapshot snapshot;
  TEST_OK(session->snapshot(snapshot));
  TEST_CHECK(snapshot.campaign_id == make_id(kBaseCampaign));
  TEST_CHECK(snapshot.content_revision == base->revision());
  TEST_CHECK(snapshot.lifecycle == CampaignLifecycle::active);
  TEST_CHECK(snapshot.current_stage == make_id("aurora.expedition:campaign.stage/trailhead"));
  TEST_CHECK(!snapshot.outcome.has_value());
  TEST_CHECK(snapshot.transition_count == 2u);
  TEST_CHECK(snapshot.simulation.completed_ticks == 2u);
  TEST_CHECK(snapshot.counters.size() == 1u);
  TEST_CHECK(snapshot.counters[0].value == 4);
  std::vector<ct::sim::EntityId> handles_before;
  for (const ct::sim::EntityId entity : session->entities().alive_entities())
    handles_before.push_back(entity);
  TEST_CHECK(handles_before.size() == 2u);

  TEST_OK(session->submit_input("prepare"));
  TEST_OK(session->submit_input("climb"));
  TEST_CHECK(session->current_stage() == make_id("aurora.expedition:campaign.stage/summit_ridge"));
  TEST_OK(session->restore(snapshot));
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(session->current_stage() == make_id("aurora.expedition:campaign.stage/trailhead"));
  TEST_CHECK(session->transition_count() == 2u);
  TEST_CHECK(session->simulation().current_tick() == 2u);
  TEST_CHECK(session->entities().alive_count() == 2u);
  std::int64_t supplies = -1;
  TEST_OK(session->counter(make_id("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 4);
  bool rope_ready = true;
  TEST_OK(session->flag(make_id("aurora.expedition:campaign.flag/rope_ready"), rope_ready));
  TEST_CHECK(!rope_ready);
  TEST_CHECK(!session->entities().is_alive(handles_before[0]));
  TEST_CHECK(!session->entities().is_alive(handles_before[1]));
  ct::sim::EntityPayload payload{};
  const Status stale_status = session->entities().get_payload(handles_before[0], payload);
  TEST_CHECK(!stale_status);
  TEST_CHECK(stale_status.diagnostics().front().code == "entity.stale_handle");
  TEST_CHECK(submit_sequence(*session, {"prepare", "climb", "raise_beacon"}));
  TEST_CHECK(session->lifecycle() == CampaignLifecycle::completed);

  auto paused_session = make_session(base, kBaseCampaign, 5);
  TEST_OK(paused_session->submit_input("scout_tide"));
  TEST_OK(paused_session->pause());
  CampaignSessionSnapshot paused_snapshot;
  TEST_OK(paused_session->snapshot(paused_snapshot));
  TEST_OK(paused_session->resume());
  TEST_OK(paused_session->restore(paused_snapshot));
  TEST_CHECK(paused_session->lifecycle() == CampaignLifecycle::paused);
  TEST_CHECK(paused_session->simulation().is_paused());
  TEST_ERROR(paused_session->submit_input("gather"), ErrorCategory::refused, "campaign.paused");
  TEST_OK(paused_session->resume());
  TEST_OK(paused_session->submit_input("gather"));

  auto validator = make_session(base, kBaseCampaign, 5);
  TEST_OK(validator->submit_input("scout_tide"));
  TEST_OK(validator->submit_input("gather"));
  CampaignSessionSnapshot valid;
  TEST_OK(validator->snapshot(valid));
  CampaignSessionSnapshot invalid = paused_snapshot;
  invalid.campaign_id = make_id(kStormCampaign);
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.snapshot_mismatch");
  invalid = valid;
  invalid.content_revision = "ct-content-v1-0000000000000000";
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.snapshot_mismatch");
  invalid = valid;
  invalid.lifecycle = CampaignLifecycle::completed;
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.current_stage = make_id("aurora.expedition:campaign.outcome/dawn_discovery");
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.outcome = make_id("aurora.expedition:campaign.outcome/dawn_discovery");
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.counters[0].value = 99;
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.counters[0].id = make_id("aurora.expedition:campaign.counter/other");
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.flags.pop_back();
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.transition_count += 1u;
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.lifecycle = CampaignLifecycle::paused;
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.simulation.paused = true;
  TEST_ERROR(validator->restore(invalid), ErrorCategory::validation, "campaign.invalid_snapshot");
  TEST_CHECK(validator->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(validator->current_stage() == make_id("aurora.expedition:campaign.stage/trailhead"));
  CampaignSessionSnapshot unchanged;
  TEST_OK(validator->snapshot(unchanged));
  TEST_CHECK(unchanged.current_stage == valid.current_stage);
  TEST_CHECK(unchanged.counters == valid.counters);
  TEST_CHECK(unchanged.flags == valid.flags);
  TEST_CHECK(unchanged.transition_count == valid.transition_count);
  return true;
}

bool test_progression_branches_and_refusals()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);

  auto refusing = make_session(base, kBaseCampaign, 42);
  TEST_CHECK(refusing->current_stage() == make_id("aurora.expedition:campaign.stage/shore"));
  TEST_OK(refusing->submit_input("gather"));
  TEST_OK(refusing->submit_input("prepare"));
  TEST_CHECK(refusing->current_stage() == make_id("aurora.expedition:campaign.stage/fork"));
  const std::uint64_t before_fingerprint = refusing->semantic_fingerprint();
  const std::uint64_t before_tick = refusing->simulation().current_tick();
  const std::uint64_t before_entities = refusing->entities().alive_count();
  TEST_ERROR_MESSAGE(refusing->submit_input("ford"), ErrorCategory::refused, "campaign.condition_unmet", "tide_read");
  TEST_CHECK(refusing->semantic_fingerprint() == before_fingerprint);
  TEST_CHECK(refusing->simulation().current_tick() == before_tick);
  TEST_CHECK(refusing->entities().alive_count() == before_entities);
  TEST_ERROR(refusing->submit_input("launch_boat"), ErrorCategory::refused, "campaign.unknown_input");
  TEST_CHECK(refusing->semantic_fingerprint() == before_fingerprint);
  TEST_ERROR(refusing->submit_input("NotValid!"), ErrorCategory::validation, "content.invalid_campaign_definition");
  TEST_CHECK(refusing->semantic_fingerprint() == before_fingerprint);

  auto climb = make_session(base, kBaseCampaign, 42);
  TEST_CHECK(submit_sequence(*climb, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(climb->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(climb->outcome() == make_id("aurora.expedition:campaign.outcome/dawn_discovery"));
  TEST_CHECK(climb->outcome_success() == std::optional<bool>(true));
  TEST_CHECK(climb->transition_count() == 5u);
  TEST_CHECK(climb->entities().alive_count() == 5u);
  std::int64_t supplies = 0;
  TEST_OK(climb->counter(make_id("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 1);
  bool beacon_lit = false;
  TEST_OK(climb->flag(make_id("aurora.expedition:campaign.flag/beacon_lit"), beacon_lit));
  TEST_CHECK(beacon_lit);

  auto river = make_session(base, kBaseCampaign, 42);
  TEST_CHECK(submit_sequence(*river, {"scout_tide", "gather", "prepare", "ford", "follow_stream"}));
  TEST_CHECK(river->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(river->outcome() == make_id("aurora.expedition:campaign.outcome/river_passage"));
  TEST_CHECK(river->outcome_success() == std::optional<bool>(true));
  TEST_CHECK(river->transition_count() == 5u);
  TEST_CHECK(river->semantic_fingerprint() != climb->semantic_fingerprint());

  auto failed = make_session(base, kBaseCampaign, 42);
  TEST_CHECK(submit_sequence(*failed, {"gather", "prepare", "climb", "turn_back"}));
  TEST_CHECK(failed->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(failed->outcome() == make_id("aurora.expedition:campaign.outcome/empty_handed"));
  TEST_CHECK(failed->outcome_success() == std::optional<bool>(false));
  TEST_CHECK(failed->transition_count() == 4u);

  std::shared_ptr<const ResolvedContent> variant = load_demo(kStormCampaign);
  auto storm = make_session(variant, kStormCampaign, 42);
  TEST_CHECK(submit_sequence(*storm, {"scout_tide", "gather", "prepare"}));
  const std::uint64_t storm_fingerprint = storm->semantic_fingerprint();
  const std::uint64_t storm_tick = storm->simulation().current_tick();
  TEST_ERROR_MESSAGE(storm->submit_input("climb"), ErrorCategory::refused, "campaign.condition_unmet",
                     "storm_advisory");
  TEST_CHECK(storm->semantic_fingerprint() == storm_fingerprint);
  TEST_CHECK(storm->simulation().current_tick() == storm_tick);
  TEST_OK(storm->submit_input("shelter"));
  TEST_CHECK(storm->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(storm->outcome() == make_id("aurora.stormwatch:campaign.outcome/storm_shelter"));
  TEST_CHECK(storm->outcome_success() == std::optional<bool>(true));
  TEST_CHECK(storm->transition_count() == 4u);

  auto storm_river = make_session(variant, kStormCampaign, 42);
  TEST_CHECK(submit_sequence(*storm_river, {"scout_tide", "gather", "prepare", "ford", "follow_stream"}));
  TEST_CHECK(storm_river->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(storm_river->outcome() == make_id("aurora.expedition:campaign.outcome/river_passage"));
  TEST_CHECK(storm_river->outcome_success() == std::optional<bool>(false));

  const std::string independent_campaign = R"(
format ct-authored-content-v1
package lantern_watch
version 1.0.0
contributor harbor_team
namespace harbor.lantern

definition harbor.lantern:campaign.definition/lantern_watch
  label "Lantern Watch"
  profile "lantern_watch"
  root lantern_watch
  bootstrap harbor.lantern:campaign.bootstrap/start
end

definition harbor.lantern:campaign.bootstrap/start
  label "Dock start"
  stage harbor.lantern:campaign.stage/dock
end

definition harbor.lantern:campaign.counter/lamps
  label "Lamps"
  minimum 0
  maximum 5
  initial 0
end

definition harbor.lantern:campaign.stage/dock
  label "Dock"
  transition light_lamp
    condition counter_at_most harbor.lantern:campaign.counter/lamps 4
    effect counter_add harbor.lantern:campaign.counter/lamps 1
    target harbor.lantern:campaign.stage/dock
  end
  transition go_pier
    condition counter_at_least harbor.lantern:campaign.counter/lamps 2
    target harbor.lantern:campaign.stage/pier
  end
end

definition harbor.lantern:campaign.stage/pier
  label "Pier"
  transition finish
    target harbor.lantern:campaign.outcome/lit
  end
end

definition harbor.lantern:campaign.outcome/lit
  label "Watch lit"
  success true
end
)";
  std::shared_ptr<const ResolvedContent> lantern_content =
    load_text(independent_campaign, "harbor.lantern:campaign.definition/lantern_watch");
  auto lantern = make_session(lantern_content, "harbor.lantern:campaign.definition/lantern_watch", 3);
  TEST_OK(lantern->submit_input("light_lamp"));
  TEST_ERROR(lantern->submit_input("go_pier"), ErrorCategory::refused, "campaign.condition_unmet");
  TEST_OK(lantern->submit_input("light_lamp"));
  TEST_OK(lantern->submit_input("go_pier"));
  TEST_CHECK(lantern->current_stage() == make_id("harbor.lantern:campaign.stage/pier"));
  TEST_OK(lantern->submit_input("finish"));
  TEST_CHECK(lantern->outcome() == make_id("harbor.lantern:campaign.outcome/lit"));
  TEST_CHECK(lantern->outcome_success() == std::optional<bool>(true));
  return true;
}

bool test_counter_bounds_and_overflow_refusal()
{
  const std::string overflow_campaign = R"(
format ct-authored-content-v1
package overflow_test
version 1.0.0
contributor overflow_author
namespace overflow.ns

definition overflow.ns:campaign.definition/overflow_test
  label "Overflow test"
  profile "overflow_profile"
  root overflow_test
  bootstrap overflow.ns:campaign.bootstrap/start
end

definition overflow.ns:campaign.bootstrap/start
  label "Start"
  stage overflow.ns:campaign.stage/loop
  initial_counter overflow.ns:campaign.counter/tally 2
end

definition overflow.ns:campaign.counter/tally
  label "Tally"
  minimum -2
  maximum 3
  initial 0
end

definition overflow.ns:campaign.stage/loop
  label "Loop"
  transition overflow_add
    effect counter_add overflow.ns:campaign.counter/tally 9223372036854775807
    target overflow.ns:campaign.stage/loop
  end
  transition over_range
    effect counter_add overflow.ns:campaign.counter/tally 2
    target overflow.ns:campaign.stage/loop
  end
  transition bad_set
    effect counter_set overflow.ns:campaign.counter/tally 4
    target overflow.ns:campaign.stage/loop
  end
end
)";
  std::shared_ptr<const ResolvedContent> content =
    load_text(overflow_campaign, "overflow.ns:campaign.definition/overflow_test");
  // The declared out-of-range counter_set is rejected before a session can be created.
  std::unique_ptr<CampaignSession> session;
  TEST_ERROR(CampaignSession::create(content, make_id("overflow.ns:campaign.definition/overflow_test"), 1, session),
             ErrorCategory::validation, "content.invalid_campaign_definition");
  TEST_CHECK(session == nullptr);

  std::string valid_campaign = overflow_campaign;
  const std::string bad_set =
    "  transition bad_set\n    effect counter_set overflow.ns:campaign.counter/tally 4\n    "
    "target overflow.ns:campaign.stage/loop\n  end\n";
  const std::size_t bad_position = valid_campaign.find(bad_set);
  TEST_CHECK(bad_position != std::string::npos);
  valid_campaign.erase(bad_position, bad_set.size());
  std::shared_ptr<const ResolvedContent> valid_content =
    load_text(valid_campaign, "overflow.ns:campaign.definition/overflow_test");
  auto valid_session = make_session(valid_content, "overflow.ns:campaign.definition/overflow_test", 1);
  const std::uint64_t fingerprint = valid_session->semantic_fingerprint();
  TEST_ERROR(valid_session->submit_input("overflow_add"), ErrorCategory::validation, "campaign.counter_out_of_range");
  TEST_CHECK(valid_session->semantic_fingerprint() == fingerprint);
  TEST_ERROR(valid_session->submit_input("over_range"), ErrorCategory::validation, "campaign.counter_out_of_range");
  TEST_CHECK(valid_session->semantic_fingerprint() == fingerprint);
  TEST_CHECK(valid_session->simulation().current_tick() == 0u);
  TEST_CHECK(valid_session->entities().alive_count() == 0u);
  return true;
}

bool test_session_independence()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);
  auto first = make_session(base, kBaseCampaign, 7);
  auto second = make_session(base, kBaseCampaign, 9);
  TEST_CHECK(first->resolved_content() == second->resolved_content());
  TEST_CHECK(first->resolved_content() == base.get());
  const std::uint64_t second_initial_fingerprint = second->semantic_fingerprint();

  TEST_OK(first->submit_input("scout_tide"));
  TEST_CHECK(second->semantic_fingerprint() == second_initial_fingerprint);
  TEST_CHECK(second->transition_count() == 0u);
  TEST_CHECK(second->entities().alive_count() == 0u);
  TEST_OK(first->submit_input("gather"));
  TEST_CHECK(second->simulation().current_tick() == 0u);
  TEST_OK(second->submit_input("scout_tide"));
  TEST_OK(first->submit_input("prepare"));
  TEST_OK(second->submit_input("gather"));
  TEST_OK(first->submit_input("climb"));
  TEST_OK(second->submit_input("prepare"));
  TEST_OK(first->submit_input("raise_beacon"));
  TEST_CHECK(first->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(second->lifecycle() == CampaignLifecycle::active);
  TEST_CHECK(second->current_stage() == make_id("aurora.expedition:campaign.stage/fork"));
  TEST_CHECK(second->transition_count() == 3u);
  TEST_CHECK(submit_sequence(*second, {"ford", "follow_stream"}));
  TEST_CHECK(second->outcome() == make_id("aurora.expedition:campaign.outcome/river_passage"));

  auto handle_session = make_session(base, kBaseCampaign, 7);
  TEST_OK(handle_session->submit_input("scout_tide"));
  TEST_CHECK(handle_session->entities().alive_count() == 1u);
  const ct::sim::EntityId first_handle = handle_session->entities().alive_entities().front();
  TEST_CHECK(first_handle.valid());
  auto other_session = make_session(base, kBaseCampaign, 7);
  TEST_CHECK(!other_session->entities().is_alive(first_handle));
  ct::sim::EntityPayload payload{};
  TEST_ERROR(other_session->entities().get_payload(first_handle, payload), ErrorCategory::validation,
             "entity.foreign_handle");
  TEST_CHECK(other_session->entities().alive_count() == 0u);

  CampaignSessionSnapshot first_snapshot;
  CampaignSessionSnapshot second_snapshot;
  TEST_OK(first->snapshot(first_snapshot));
  TEST_OK(second->snapshot(second_snapshot));
  TEST_CHECK(first_snapshot.simulation.rng_streams.size() == 1u);
  TEST_CHECK(second_snapshot.simulation.rng_streams.size() == 1u);
  TEST_CHECK(first_snapshot.simulation.rng_streams[0].seed == 7u);
  TEST_CHECK(second_snapshot.simulation.rng_streams[0].seed == 9u);
  TEST_CHECK(first_snapshot.simulation.rng_streams[0] != second_snapshot.simulation.rng_streams[0]);

  std::shared_ptr<const ResolvedContent> variant = load_demo(kStormCampaign);
  auto base_session = make_session(base, kBaseCampaign, 42);
  auto variant_session = make_session(variant, kStormCampaign, 42);
  TEST_CHECK(base_session->resolved_content() != variant_session->resolved_content());
  TEST_CHECK(base_session->content_revision() != variant_session->content_revision());
  TEST_CHECK(submit_sequence(*base_session, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(submit_sequence(*variant_session, {"scout_tide", "gather", "prepare", "shelter"}));
  TEST_CHECK(base_session->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(variant_session->lifecycle() == CampaignLifecycle::completed);
  TEST_CHECK(base_session->outcome() != variant_session->outcome());
  TEST_CHECK(variant_session->outcome() == make_id("aurora.stormwatch:campaign.outcome/storm_shelter"));
  return true;
}

bool test_determinism_trace_and_fingerprints()
{
  std::shared_ptr<const ResolvedContent> base = load_demo(kBaseCampaign);
  const std::vector<std::string_view> inputs = {"scout_tide", "gather", "prepare", "climb", "raise_beacon"};

  auto plain_a = make_session(base, kBaseCampaign, 123);
  auto plain_b = make_session(base, kBaseCampaign, 123);
  for (const std::string_view input : inputs)
  {
    TEST_OK(plain_a->submit_input(input));
    TEST_OK(plain_b->submit_input(input));
  }
  TEST_CHECK(plain_a->semantic_fingerprint() == plain_b->semantic_fingerprint());
  TEST_CHECK(plain_a->simulation().state_fingerprint() == plain_b->simulation().state_fingerprint());
  TEST_CHECK(plain_a->trace().empty());
  TEST_CHECK(plain_a->trace_text().empty());
  TEST_CHECK(plain_a->trace_fingerprint() == ct::sim::trace_fingerprint({}));

  CampaignOptions trace_options;
  trace_options.enable_trace = true;
  trace_options.max_trace_events = 1024;
  auto traced = make_session(base, kBaseCampaign, 123, trace_options);
  for (const std::string_view input : inputs)
    TEST_OK(traced->submit_input(input));
  TEST_CHECK(traced->semantic_fingerprint() == plain_a->semantic_fingerprint());
  TEST_CHECK(traced->simulation().state_fingerprint() == plain_a->simulation().state_fingerprint());
  TEST_CHECK(!traced->trace().empty());
  TEST_CHECK(traced->simulation().trace_dropped() == 0u);
  const std::string trace_text = traced->trace_text();
  TEST_CHECK(trace_text.find("campaign_decision:") != std::string::npos);
  TEST_CHECK(trace_text.find("campaign_input") == std::string::npos);
  TEST_CHECK(trace_text.find("scout_tide") != std::string::npos);
  TEST_CHECK(trace_text.find("campaign_outcome:aurora.expedition:campaign.outcome/dawn_discovery:success") !=
             std::string::npos);
  TEST_CHECK(traced->trace_fingerprint() == ct::sim::trace_fingerprint(traced->trace()));

  CampaignOptions bounded_options;
  bounded_options.enable_trace = true;
  bounded_options.max_trace_events = 5;
  auto bounded = make_session(base, kBaseCampaign, 123, bounded_options);
  for (const std::string_view input : inputs)
    TEST_OK(bounded->submit_input(input));
  TEST_CHECK(bounded->trace().size() == 5u);
  TEST_CHECK(bounded->simulation().trace_dropped() > 0u);
  TEST_CHECK(bounded->semantic_fingerprint() == plain_a->semantic_fingerprint());

  auto other_seed = make_session(base, kBaseCampaign, 124);
  for (const std::string_view input : inputs)
    TEST_OK(other_seed->submit_input(input));
  TEST_CHECK(other_seed->outcome() == plain_a->outcome());
  TEST_CHECK(other_seed->transition_count() == plain_a->transition_count());
  TEST_CHECK(other_seed->semantic_fingerprint() != plain_a->semantic_fingerprint());

  auto replay = make_session(base, kBaseCampaign, 123);
  for (const std::string_view input : inputs)
    TEST_OK(replay->submit_input(input));
  TEST_CHECK(replay->semantic_fingerprint() == plain_a->semantic_fingerprint());
  return true;
}

} // namespace

int main()
{
  if (!test_bootstrap_validation_and_publication())
    return 1;
  if (!test_lifecycle_and_restart())
    return 1;
  if (!test_snapshot_restore_and_validation())
    return 1;
  if (!test_progression_branches_and_refusals())
    return 1;
  if (!test_counter_bounds_and_overflow_refusal())
    return 1;
  if (!test_session_independence())
    return 1;
  if (!test_determinism_trace_and_fingerprints())
    return 1;
  std::cout << "m4-campaign: all checks passed\n";
  return 0;
}
