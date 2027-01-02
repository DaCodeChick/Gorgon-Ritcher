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

using CT::Campaign::CampaignLifecycle;
using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Campaign::CampaignSessionSnapshot;
using CT::Content::ContentID;
using CT::Content::ContentPackage;
using CT::Content::PackageCatalog;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;

constexpr std::string_view BaseCampaign = "aurora.expedition:campaign.definition/aurora_expedition";
constexpr std::string_view StormCampaign = "aurora.stormwatch:campaign.definition/storm_watch";

std::filesystem::path DemoRoot()
{
  return std::filesystem::path(CT_M4_CAMPAIGN_ROOT);
}

ContentID MakeID(std::string_view text)
{
  ContentID id;
  const Status status = ContentID::Parse(text, id);
  if (!status)
    std::abort();
  return id;
}

std::shared_ptr<const ResolvedContent> LoadDemo(std::string_view campaignText)
{
  CT::ContentIO::AuthoredContentSet set;
  if (auto status = CT::ContentIO::IngestAuthoredContentDirectory(DemoRoot(), set); !status)
    std::abort();
  std::shared_ptr<const ResolvedContent> content;
  if (auto status = CT::ContentIO::ResolveAuthoredCampaign(set.catalog, MakeID(campaignText), content); !status)
    std::abort();
  return content;
}

std::shared_ptr<const ResolvedContent> LoadText(std::string_view packageText, std::string_view campaignText)
{
  ContentPackage package;
  if (auto status = CT::ContentIO::ParsePackageText(packageText, "fixture.ctpkg", package); !status)
    std::abort();
  PackageCatalog catalog;
  if (auto status = catalog.Add(package); !status)
    std::abort();
  std::shared_ptr<const ResolvedContent> content;
  if (auto status = CT::ContentIO::ResolveAuthoredCampaign(catalog, MakeID(campaignText), content); !status)
    std::abort();
  return content;
}

std::unique_ptr<CampaignSession> MakeSession(const std::shared_ptr<const ResolvedContent>& content,
                                             std::string_view campaignText, std::uint64_t seed,
                                             CampaignOptions options = {})
{
  std::unique_ptr<CampaignSession> session;
  if (auto status = CampaignSession::Create(content, MakeID(campaignText), seed, session, options); !status)
    std::abort();
  return session;
}

bool SubmitSequence(CampaignSession& session, std::initializer_list<std::string_view> inputs)
{
  for (const std::string_view input : inputs)
  {
    const Status status = session.SubmitInput(input);
    if (!status)
    {
      const auto& diagnostic = status.Diagnostics().front();
      std::cerr << "FAIL submit_sequence input '" << input << "': " << diagnostic.code << ": " << diagnostic.message
                << '\n';
      return false;
    }
  }
  return true;
}

bool TestBootstrapValidationAndPublication()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);
  const ContentID campaignID = MakeID(BaseCampaign);

  std::unique_ptr<CampaignSession> empty;
  TEST_ERROR(CampaignSession::Create(nullptr, campaignID, 42, empty), ErrorCategory::Validation, "content.missing");
  TEST_CHECK(empty == nullptr);

  ContentID nonCampaignID = MakeID("aurora.expedition:campaign.stage/shore");
  TEST_ERROR(CampaignSession::Create(base, nonCampaignID, 42, empty), ErrorCategory::Validation,
             "content.invalid_identity");
  ContentID missingID = MakeID("aurora.expedition:campaign.definition/missing");
  TEST_ERROR(CampaignSession::Create(base, missingID, 42, empty), ErrorCategory::Validation,
             "content.missing_campaign");
  TEST_CHECK(empty == nullptr);

  std::unique_ptr<CampaignSession> session;
  TEST_OK(CampaignSession::Create(base, campaignID, 42, session));
  TEST_CHECK(session != nullptr);
  CampaignSession* const originalPointer = session.get();
  TEST_ERROR(CampaignSession::Create(base, missingID, 7, session), ErrorCategory::Validation,
             "content.missing_campaign");
  TEST_CHECK(session.get() == originalPointer);
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Active);

  TEST_CHECK(session->CampaignID() == campaignID);
  TEST_CHECK(session->ResolvedContent() == base.get());
  TEST_CHECK(session->ContentRevision() == base->Revision());
  TEST_CHECK(session->Seed() == 42u);
  TEST_CHECK(session->CurrentStage() == MakeID("aurora.expedition:campaign.stage/shore"));
  TEST_CHECK(!session->Outcome().has_value());
  TEST_CHECK(!session->OutcomeSuccess().has_value());
  TEST_CHECK(session->TransitionCount() == 0u);
  TEST_CHECK(session->Simulation().CurrentTick() == 0u);
  TEST_CHECK(session->Entities().AliveCount() == 0u);
  std::int64_t supplies = -1;
  TEST_OK(session->Counter(MakeID("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 1);
  bool ropeReady = true;
  TEST_OK(session->Flag(MakeID("aurora.expedition:campaign.flag/rope_ready"), ropeReady));
  TEST_CHECK(!ropeReady);
  bool tideRead = true;
  TEST_OK(session->Flag(MakeID("aurora.expedition:campaign.flag/tide_read"), tideRead));
  TEST_CHECK(!tideRead);

  std::int64_t unchangedValue = 77;
  TEST_ERROR(session->Counter(MakeID("aurora.expedition:campaign.counter/missing"), unchangedValue),
             ErrorCategory::Validation, "campaign.unknown_counter");
  TEST_CHECK(unchangedValue == 77);
  bool unchangedFlag = true;
  TEST_ERROR(session->Flag(MakeID("aurora.expedition:campaign.flag/missing"), unchangedFlag), ErrorCategory::Validation,
             "campaign.unknown_flag");
  TEST_CHECK(unchangedFlag);

  std::shared_ptr<const ResolvedContent> profileContent;
  PackageCatalog catalog;
  ContentPackage basePackage;
  std::ifstream stream(DemoRoot() / "base.ctpkg", std::ios::binary);
  std::string baseText((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  TEST_CHECK(!baseText.empty());
  TEST_OK(CT::ContentIO::ParsePackageText(baseText, "base.ctpkg", basePackage));
  TEST_OK(catalog.Add(basePackage));
  CT::Content::ContentProfile wrongProfile;
  wrongProfile.name = "another_profile";
  CT::Content::PackageID basePackageID;
  TEST_OK(CT::Content::ParsePackageID("aurora_expedition", basePackageID));
  wrongProfile.packages = {basePackageID};
  TEST_OK(CT::Content::ResolveContent(catalog, wrongProfile, profileContent));
  std::unique_ptr<CampaignSession> mismatched;
  TEST_ERROR(CampaignSession::Create(profileContent, campaignID, 42, mismatched), ErrorCategory::Validation,
             "content.campaign_profile_mismatch");
  TEST_CHECK(mismatched == nullptr);
  return true;
}

bool TestLifecycleAndRestart()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);
  const ContentID campaignID = MakeID(BaseCampaign);

  auto session = MakeSession(base, BaseCampaign, 11);
  TEST_OK(session->Pause());
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Paused);
  TEST_CHECK(session->Simulation().IsPaused());
  const std::uint64_t pausedFingerprint = session->SemanticFingerprint();
  TEST_ERROR(session->SubmitInput("scout_tide"), ErrorCategory::Refused, "campaign.paused");
  TEST_CHECK(session->SemanticFingerprint() == pausedFingerprint);
  TEST_CHECK(session->Simulation().CurrentTick() == 0u);
  TEST_ERROR(session->Pause(), ErrorCategory::Refused, "campaign.already_paused");
  TEST_OK(session->Resume());
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Active);
  TEST_ERROR(session->Resume(), ErrorCategory::Refused, "campaign.not_paused");

  CampaignSessionSnapshot pausedSnapshot;
  TEST_OK(session->Pause());
  TEST_OK(session->Snapshot(pausedSnapshot));
  TEST_CHECK(pausedSnapshot.lifecycle == CampaignLifecycle::Paused);
  TEST_CHECK(pausedSnapshot.simulation.paused);
  TEST_OK(session->Resume());

  TEST_OK(session->Terminate());
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Terminated);
  TEST_CHECK(session->Simulation().IsStopped());
  TEST_ERROR(session->SubmitInput("scout_tide"), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Pause(), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Resume(), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Terminate(), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Snapshot(pausedSnapshot), ErrorCategory::Refused, "campaign.terminated");
  TEST_ERROR(session->Restore(pausedSnapshot), ErrorCategory::Refused, "campaign.terminated");
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Terminated);

  auto freshAfterTermination = MakeSession(base, BaseCampaign, 11);
  TEST_CHECK(freshAfterTermination->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(freshAfterTermination->CurrentStage() == MakeID("aurora.expedition:campaign.stage/shore"));

  auto completing = MakeSession(base, BaseCampaign, 11);
  TEST_CHECK(SubmitSequence(*completing, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(completing->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(completing->Outcome() == MakeID("aurora.expedition:campaign.outcome/dawn_discovery"));
  TEST_CHECK(completing->OutcomeSuccess() == std::optional<bool>(true));
  const std::uint64_t completedFingerprint = completing->SemanticFingerprint();
  const std::uint64_t completedTick = completing->Simulation().CurrentTick();
  TEST_ERROR(completing->SubmitInput("raise_beacon"), ErrorCategory::Refused, "campaign.completed");
  TEST_ERROR(completing->Pause(), ErrorCategory::Refused, "campaign.completed");
  TEST_ERROR(completing->Resume(), ErrorCategory::Refused, "campaign.completed");
  TEST_ERROR(completing->Terminate(), ErrorCategory::Refused, "campaign.completed");
  TEST_CHECK(completing->SemanticFingerprint() == completedFingerprint);
  TEST_CHECK(completing->Simulation().CurrentTick() == completedTick);

  CampaignSessionSnapshot activeSnapshot;
  auto restoring = MakeSession(base, BaseCampaign, 11);
  TEST_OK(restoring->SubmitInput("scout_tide"));
  TEST_OK(restoring->Snapshot(activeSnapshot));
  TEST_OK(restoring->SubmitInput("gather"));
  TEST_OK(restoring->SubmitInput("prepare"));
  TEST_OK(restoring->SubmitInput("climb"));
  TEST_OK(restoring->SubmitInput("raise_beacon"));
  TEST_CHECK(restoring->Lifecycle() == CampaignLifecycle::Completed);
  TEST_ERROR(restoring->Restore(activeSnapshot), ErrorCategory::Refused, "campaign.completed");
  CampaignSessionSnapshot completedSnapshot;
  TEST_OK(completing->Snapshot(completedSnapshot));
  TEST_CHECK(completedSnapshot.lifecycle == CampaignLifecycle::Completed);

  auto target = MakeSession(base, BaseCampaign, 11);
  TEST_ERROR(target->Restore(completedSnapshot), ErrorCategory::Validation, "campaign.invalid_snapshot");
  TEST_CHECK(target->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(target->CurrentStage() == MakeID("aurora.expedition:campaign.stage/shore"));

  auto freshAfterCompletion = MakeSession(base, BaseCampaign, 11);
  TEST_CHECK(freshAfterCompletion->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(freshAfterCompletion->TransitionCount() == 0u);
  TEST_CHECK(freshAfterCompletion->CurrentStage() == MakeID("aurora.expedition:campaign.stage/shore"));
  return true;
}

bool TestSnapshotRestoreAndValidation()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);
  auto session = MakeSession(base, BaseCampaign, 5);
  TEST_OK(session->SubmitInput("scout_tide"));
  TEST_OK(session->SubmitInput("gather"));
  CampaignSessionSnapshot snapshot;
  TEST_OK(session->Snapshot(snapshot));
  TEST_CHECK(snapshot.campaignID == MakeID(BaseCampaign));
  TEST_CHECK(snapshot.contentRevision == base->Revision());
  TEST_CHECK(snapshot.lifecycle == CampaignLifecycle::Active);
  TEST_CHECK(snapshot.currentStage == MakeID("aurora.expedition:campaign.stage/trailhead"));
  TEST_CHECK(!snapshot.outcome.has_value());
  TEST_CHECK(snapshot.transitionCount == 2u);
  TEST_CHECK(snapshot.simulation.completedTicks == 2u);
  TEST_CHECK(snapshot.counters.size() == 1u);
  TEST_CHECK(snapshot.counters[0].value == 4);
  std::vector<CT::Sim::EntityID> handlesBefore;
  for (const CT::Sim::EntityID entity : session->Entities().AliveEntities())
    handlesBefore.push_back(entity);
  TEST_CHECK(handlesBefore.size() == 2u);

  TEST_OK(session->SubmitInput("prepare"));
  TEST_OK(session->SubmitInput("climb"));
  TEST_CHECK(session->CurrentStage() == MakeID("aurora.expedition:campaign.stage/summit_ridge"));
  TEST_OK(session->Restore(snapshot));
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(session->CurrentStage() == MakeID("aurora.expedition:campaign.stage/trailhead"));
  TEST_CHECK(session->TransitionCount() == 2u);
  TEST_CHECK(session->Simulation().CurrentTick() == 2u);
  TEST_CHECK(session->Entities().AliveCount() == 2u);
  std::int64_t supplies = -1;
  TEST_OK(session->Counter(MakeID("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 4);
  bool ropeReady = true;
  TEST_OK(session->Flag(MakeID("aurora.expedition:campaign.flag/rope_ready"), ropeReady));
  TEST_CHECK(!ropeReady);
  TEST_CHECK(!session->Entities().IsAlive(handlesBefore[0]));
  TEST_CHECK(!session->Entities().IsAlive(handlesBefore[1]));
  CT::Sim::EntityPayload payload{};
  const Status staleStatus = session->Entities().GetPayload(handlesBefore[0], payload);
  TEST_CHECK(!staleStatus);
  TEST_CHECK(staleStatus.Diagnostics().front().code == "entity.stale_handle");
  TEST_CHECK(SubmitSequence(*session, {"prepare", "climb", "raise_beacon"}));
  TEST_CHECK(session->Lifecycle() == CampaignLifecycle::Completed);

  auto pausedSession = MakeSession(base, BaseCampaign, 5);
  TEST_OK(pausedSession->SubmitInput("scout_tide"));
  TEST_OK(pausedSession->Pause());
  CampaignSessionSnapshot pausedSnapshot;
  TEST_OK(pausedSession->Snapshot(pausedSnapshot));
  TEST_OK(pausedSession->Resume());
  TEST_OK(pausedSession->Restore(pausedSnapshot));
  TEST_CHECK(pausedSession->Lifecycle() == CampaignLifecycle::Paused);
  TEST_CHECK(pausedSession->Simulation().IsPaused());
  TEST_ERROR(pausedSession->SubmitInput("gather"), ErrorCategory::Refused, "campaign.paused");
  TEST_OK(pausedSession->Resume());
  TEST_OK(pausedSession->SubmitInput("gather"));

  auto validator = MakeSession(base, BaseCampaign, 5);
  TEST_OK(validator->SubmitInput("scout_tide"));
  TEST_OK(validator->SubmitInput("gather"));
  CampaignSessionSnapshot valid;
  TEST_OK(validator->Snapshot(valid));
  CampaignSessionSnapshot invalid = pausedSnapshot;
  invalid.campaignID = MakeID(StormCampaign);
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.snapshot_mismatch");
  invalid = valid;
  invalid.contentRevision = "ct-content-v1-0000000000000000";
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.snapshot_mismatch");
  invalid = valid;
  invalid.lifecycle = CampaignLifecycle::Completed;
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.currentStage = MakeID("aurora.expedition:campaign.outcome/dawn_discovery");
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.outcome = MakeID("aurora.expedition:campaign.outcome/dawn_discovery");
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.counters[0].value = 99;
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.counters[0].id = MakeID("aurora.expedition:campaign.counter/other");
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.flags.pop_back();
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.transitionCount += 1u;
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.lifecycle = CampaignLifecycle::Paused;
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  invalid = valid;
  invalid.simulation.paused = true;
  TEST_ERROR(validator->Restore(invalid), ErrorCategory::Validation, "campaign.invalid_snapshot");
  TEST_CHECK(validator->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(validator->CurrentStage() == MakeID("aurora.expedition:campaign.stage/trailhead"));
  CampaignSessionSnapshot unchanged;
  TEST_OK(validator->Snapshot(unchanged));
  TEST_CHECK(unchanged.currentStage == valid.currentStage);
  TEST_CHECK(unchanged.counters == valid.counters);
  TEST_CHECK(unchanged.flags == valid.flags);
  TEST_CHECK(unchanged.transitionCount == valid.transitionCount);
  return true;
}

bool TestProgressionBranchesAndRefusals()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);

  auto refusing = MakeSession(base, BaseCampaign, 42);
  TEST_CHECK(refusing->CurrentStage() == MakeID("aurora.expedition:campaign.stage/shore"));
  TEST_OK(refusing->SubmitInput("gather"));
  TEST_OK(refusing->SubmitInput("prepare"));
  TEST_CHECK(refusing->CurrentStage() == MakeID("aurora.expedition:campaign.stage/fork"));
  const std::uint64_t beforeFingerprint = refusing->SemanticFingerprint();
  const std::uint64_t beforeTick = refusing->Simulation().CurrentTick();
  const std::uint64_t beforeEntities = refusing->Entities().AliveCount();
  TEST_ERROR_MESSAGE(refusing->SubmitInput("ford"), ErrorCategory::Refused, "campaign.condition_unmet", "tide_read");
  TEST_CHECK(refusing->SemanticFingerprint() == beforeFingerprint);
  TEST_CHECK(refusing->Simulation().CurrentTick() == beforeTick);
  TEST_CHECK(refusing->Entities().AliveCount() == beforeEntities);
  TEST_ERROR(refusing->SubmitInput("launch_boat"), ErrorCategory::Refused, "campaign.unknown_input");
  TEST_CHECK(refusing->SemanticFingerprint() == beforeFingerprint);
  TEST_ERROR(refusing->SubmitInput("NotValid!"), ErrorCategory::Validation, "content.invalid_campaign_definition");
  TEST_CHECK(refusing->SemanticFingerprint() == beforeFingerprint);

  auto climb = MakeSession(base, BaseCampaign, 42);
  TEST_CHECK(SubmitSequence(*climb, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(climb->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(climb->Outcome() == MakeID("aurora.expedition:campaign.outcome/dawn_discovery"));
  TEST_CHECK(climb->OutcomeSuccess() == std::optional<bool>(true));
  TEST_CHECK(climb->TransitionCount() == 5u);
  TEST_CHECK(climb->Entities().AliveCount() == 5u);
  std::int64_t supplies = 0;
  TEST_OK(climb->Counter(MakeID("aurora.expedition:campaign.counter/supplies"), supplies));
  TEST_CHECK(supplies == 1);
  bool beaconLit = false;
  TEST_OK(climb->Flag(MakeID("aurora.expedition:campaign.flag/beacon_lit"), beaconLit));
  TEST_CHECK(beaconLit);

  auto river = MakeSession(base, BaseCampaign, 42);
  TEST_CHECK(SubmitSequence(*river, {"scout_tide", "gather", "prepare", "ford", "follow_stream"}));
  TEST_CHECK(river->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(river->Outcome() == MakeID("aurora.expedition:campaign.outcome/river_passage"));
  TEST_CHECK(river->OutcomeSuccess() == std::optional<bool>(true));
  TEST_CHECK(river->TransitionCount() == 5u);
  TEST_CHECK(river->SemanticFingerprint() != climb->SemanticFingerprint());

  auto failed = MakeSession(base, BaseCampaign, 42);
  TEST_CHECK(SubmitSequence(*failed, {"gather", "prepare", "climb", "turn_back"}));
  TEST_CHECK(failed->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(failed->Outcome() == MakeID("aurora.expedition:campaign.outcome/empty_handed"));
  TEST_CHECK(failed->OutcomeSuccess() == std::optional<bool>(false));
  TEST_CHECK(failed->TransitionCount() == 4u);

  std::shared_ptr<const ResolvedContent> variant = LoadDemo(StormCampaign);
  auto storm = MakeSession(variant, StormCampaign, 42);
  TEST_CHECK(SubmitSequence(*storm, {"scout_tide", "gather", "prepare"}));
  const std::uint64_t stormFingerprint = storm->SemanticFingerprint();
  const std::uint64_t stormTick = storm->Simulation().CurrentTick();
  TEST_ERROR_MESSAGE(storm->SubmitInput("climb"), ErrorCategory::Refused, "campaign.condition_unmet", "storm_advisory");
  TEST_CHECK(storm->SemanticFingerprint() == stormFingerprint);
  TEST_CHECK(storm->Simulation().CurrentTick() == stormTick);
  TEST_OK(storm->SubmitInput("shelter"));
  TEST_CHECK(storm->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(storm->Outcome() == MakeID("aurora.stormwatch:campaign.outcome/storm_shelter"));
  TEST_CHECK(storm->OutcomeSuccess() == std::optional<bool>(true));
  TEST_CHECK(storm->TransitionCount() == 4u);

  auto stormRiver = MakeSession(variant, StormCampaign, 42);
  TEST_CHECK(SubmitSequence(*stormRiver, {"scout_tide", "gather", "prepare", "ford", "follow_stream"}));
  TEST_CHECK(stormRiver->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(stormRiver->Outcome() == MakeID("aurora.expedition:campaign.outcome/river_passage"));
  TEST_CHECK(stormRiver->OutcomeSuccess() == std::optional<bool>(false));

  const std::string independentCampaign = R"(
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
  std::shared_ptr<const ResolvedContent> lanternContent =
    LoadText(independentCampaign, "harbor.lantern:campaign.definition/lantern_watch");
  auto lantern = MakeSession(lanternContent, "harbor.lantern:campaign.definition/lantern_watch", 3);
  TEST_OK(lantern->SubmitInput("light_lamp"));
  TEST_ERROR(lantern->SubmitInput("go_pier"), ErrorCategory::Refused, "campaign.condition_unmet");
  TEST_OK(lantern->SubmitInput("light_lamp"));
  TEST_OK(lantern->SubmitInput("go_pier"));
  TEST_CHECK(lantern->CurrentStage() == MakeID("harbor.lantern:campaign.stage/pier"));
  TEST_OK(lantern->SubmitInput("finish"));
  TEST_CHECK(lantern->Outcome() == MakeID("harbor.lantern:campaign.outcome/lit"));
  TEST_CHECK(lantern->OutcomeSuccess() == std::optional<bool>(true));
  return true;
}

bool TestCounterBoundsAndOverflowRefusal()
{
  const std::string overflowCampaign = R"(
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
    LoadText(overflowCampaign, "overflow.ns:campaign.definition/overflow_test");
  // The declared out-of-range counter_set is rejected before a session can be created.
  std::unique_ptr<CampaignSession> session;
  TEST_ERROR(CampaignSession::Create(content, MakeID("overflow.ns:campaign.definition/overflow_test"), 1, session),
             ErrorCategory::Validation, "content.invalid_campaign_definition");
  TEST_CHECK(session == nullptr);

  std::string validCampaign = overflowCampaign;
  const std::string badSet =
    "  transition bad_set\n    effect counter_set overflow.ns:campaign.counter/tally 4\n    "
    "target overflow.ns:campaign.stage/loop\n  end\n";
  const std::size_t badPosition = validCampaign.find(badSet);
  TEST_CHECK(badPosition != std::string::npos);
  validCampaign.erase(badPosition, badSet.size());
  std::shared_ptr<const ResolvedContent> validContent =
    LoadText(validCampaign, "overflow.ns:campaign.definition/overflow_test");
  auto validSession = MakeSession(validContent, "overflow.ns:campaign.definition/overflow_test", 1);
  const std::uint64_t fingerprint = validSession->SemanticFingerprint();
  TEST_ERROR(validSession->SubmitInput("overflow_add"), ErrorCategory::Validation, "campaign.counter_out_of_range");
  TEST_CHECK(validSession->SemanticFingerprint() == fingerprint);
  TEST_ERROR(validSession->SubmitInput("over_range"), ErrorCategory::Validation, "campaign.counter_out_of_range");
  TEST_CHECK(validSession->SemanticFingerprint() == fingerprint);
  TEST_CHECK(validSession->Simulation().CurrentTick() == 0u);
  TEST_CHECK(validSession->Entities().AliveCount() == 0u);
  return true;
}

bool TestSessionIndependence()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);
  auto first = MakeSession(base, BaseCampaign, 7);
  auto second = MakeSession(base, BaseCampaign, 9);
  TEST_CHECK(first->ResolvedContent() == second->ResolvedContent());
  TEST_CHECK(first->ResolvedContent() == base.get());
  const std::uint64_t secondInitialFingerprint = second->SemanticFingerprint();

  TEST_OK(first->SubmitInput("scout_tide"));
  TEST_CHECK(second->SemanticFingerprint() == secondInitialFingerprint);
  TEST_CHECK(second->TransitionCount() == 0u);
  TEST_CHECK(second->Entities().AliveCount() == 0u);
  TEST_OK(first->SubmitInput("gather"));
  TEST_CHECK(second->Simulation().CurrentTick() == 0u);
  TEST_OK(second->SubmitInput("scout_tide"));
  TEST_OK(first->SubmitInput("prepare"));
  TEST_OK(second->SubmitInput("gather"));
  TEST_OK(first->SubmitInput("climb"));
  TEST_OK(second->SubmitInput("prepare"));
  TEST_OK(first->SubmitInput("raise_beacon"));
  TEST_CHECK(first->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(second->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(second->CurrentStage() == MakeID("aurora.expedition:campaign.stage/fork"));
  TEST_CHECK(second->TransitionCount() == 3u);
  TEST_CHECK(SubmitSequence(*second, {"ford", "follow_stream"}));
  TEST_CHECK(second->Outcome() == MakeID("aurora.expedition:campaign.outcome/river_passage"));

  auto handleSession = MakeSession(base, BaseCampaign, 7);
  TEST_OK(handleSession->SubmitInput("scout_tide"));
  TEST_CHECK(handleSession->Entities().AliveCount() == 1u);
  const CT::Sim::EntityID firstHandle = handleSession->Entities().AliveEntities().front();
  TEST_CHECK(firstHandle.Valid());
  auto otherSession = MakeSession(base, BaseCampaign, 7);
  TEST_CHECK(!otherSession->Entities().IsAlive(firstHandle));
  CT::Sim::EntityPayload payload{};
  TEST_ERROR(otherSession->Entities().GetPayload(firstHandle, payload), ErrorCategory::Validation,
             "entity.foreign_handle");
  TEST_CHECK(otherSession->Entities().AliveCount() == 0u);

  CampaignSessionSnapshot firstSnapshot;
  CampaignSessionSnapshot secondSnapshot;
  TEST_OK(first->Snapshot(firstSnapshot));
  TEST_OK(second->Snapshot(secondSnapshot));
  TEST_CHECK(firstSnapshot.simulation.rngStreams.size() == 1u);
  TEST_CHECK(secondSnapshot.simulation.rngStreams.size() == 1u);
  TEST_CHECK(firstSnapshot.simulation.rngStreams[0].seed == 7u);
  TEST_CHECK(secondSnapshot.simulation.rngStreams[0].seed == 9u);
  TEST_CHECK(firstSnapshot.simulation.rngStreams[0] != secondSnapshot.simulation.rngStreams[0]);

  std::shared_ptr<const ResolvedContent> variant = LoadDemo(StormCampaign);
  auto baseSession = MakeSession(base, BaseCampaign, 42);
  auto variantSession = MakeSession(variant, StormCampaign, 42);
  TEST_CHECK(baseSession->ResolvedContent() != variantSession->ResolvedContent());
  TEST_CHECK(baseSession->ContentRevision() != variantSession->ContentRevision());
  TEST_CHECK(SubmitSequence(*baseSession, {"scout_tide", "gather", "prepare", "climb", "raise_beacon"}));
  TEST_CHECK(SubmitSequence(*variantSession, {"scout_tide", "gather", "prepare", "shelter"}));
  TEST_CHECK(baseSession->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(variantSession->Lifecycle() == CampaignLifecycle::Completed);
  TEST_CHECK(baseSession->Outcome() != variantSession->Outcome());
  TEST_CHECK(variantSession->Outcome() == MakeID("aurora.stormwatch:campaign.outcome/storm_shelter"));
  return true;
}

bool TestDeterminismTraceAndFingerprints()
{
  std::shared_ptr<const ResolvedContent> base = LoadDemo(BaseCampaign);
  const std::vector<std::string_view> inputs = {"scout_tide", "gather", "prepare", "climb", "raise_beacon"};

  auto plainA = MakeSession(base, BaseCampaign, 123);
  auto plainB = MakeSession(base, BaseCampaign, 123);
  for (const std::string_view input : inputs)
  {
    TEST_OK(plainA->SubmitInput(input));
    TEST_OK(plainB->SubmitInput(input));
  }
  TEST_CHECK(plainA->SemanticFingerprint() == plainB->SemanticFingerprint());
  TEST_CHECK(plainA->Simulation().StateFingerprint() == plainB->Simulation().StateFingerprint());
  TEST_CHECK(plainA->Trace().empty());
  TEST_CHECK(plainA->TraceText().empty());
  TEST_CHECK(plainA->TraceFingerprint() == CT::Sim::TraceFingerprint({}));

  CampaignOptions traceOptions;
  traceOptions.enableTrace = true;
  traceOptions.maxTraceEvents = 1024;
  auto traced = MakeSession(base, BaseCampaign, 123, traceOptions);
  for (const std::string_view input : inputs)
    TEST_OK(traced->SubmitInput(input));
  TEST_CHECK(traced->SemanticFingerprint() == plainA->SemanticFingerprint());
  TEST_CHECK(traced->Simulation().StateFingerprint() == plainA->Simulation().StateFingerprint());
  TEST_CHECK(!traced->Trace().empty());
  TEST_CHECK(traced->Simulation().TraceDropped() == 0u);
  const std::string traceText = traced->TraceText();
  TEST_CHECK(traceText.find("campaign_decision:") != std::string::npos);
  TEST_CHECK(traceText.find("campaign_input") == std::string::npos);
  TEST_CHECK(traceText.find("scout_tide") != std::string::npos);
  TEST_CHECK(traceText.find("campaign_outcome:aurora.expedition:campaign.outcome/dawn_discovery:success") !=
             std::string::npos);
  TEST_CHECK(traced->TraceFingerprint() == CT::Sim::TraceFingerprint(traced->Trace()));

  CampaignOptions boundedOptions;
  boundedOptions.enableTrace = true;
  boundedOptions.maxTraceEvents = 5;
  auto bounded = MakeSession(base, BaseCampaign, 123, boundedOptions);
  for (const std::string_view input : inputs)
    TEST_OK(bounded->SubmitInput(input));
  TEST_CHECK(bounded->Trace().size() == 5u);
  TEST_CHECK(bounded->Simulation().TraceDropped() > 0u);
  TEST_CHECK(bounded->SemanticFingerprint() == plainA->SemanticFingerprint());

  auto otherSeed = MakeSession(base, BaseCampaign, 124);
  for (const std::string_view input : inputs)
    TEST_OK(otherSeed->SubmitInput(input));
  TEST_CHECK(otherSeed->Outcome() == plainA->Outcome());
  TEST_CHECK(otherSeed->TransitionCount() == plainA->TransitionCount());
  TEST_CHECK(otherSeed->SemanticFingerprint() != plainA->SemanticFingerprint());

  auto replay = MakeSession(base, BaseCampaign, 123);
  for (const std::string_view input : inputs)
    TEST_OK(replay->SubmitInput(input));
  TEST_CHECK(replay->SemanticFingerprint() == plainA->SemanticFingerprint());
  return true;
}

} // namespace

int main()
{
  if (!TestBootstrapValidationAndPublication())
    return 1;
  if (!TestLifecycleAndRestart())
    return 1;
  if (!TestSnapshotRestoreAndValidation())
    return 1;
  if (!TestProgressionBranchesAndRefusals())
    return 1;
  if (!TestCounterBoundsAndOverflowRefusal())
    return 1;
  if (!TestSessionIndependence())
    return 1;
  if (!TestDeterminismTraceAndFingerprints())
    return 1;
  std::cout << "m4-campaign: all checks passed\n";
  return 0;
}
