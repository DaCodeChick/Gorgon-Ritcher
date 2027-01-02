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

using TestSupport::CopyTree;
using TestSupport::ReadText;
using TestSupport::ReplaceOnce;
using TestSupport::TemporaryDirectory;
using TestSupport::WriteText;

namespace
{

using CT::Battle::BattleCampaignState;
using CT::Battle::BattleLifecycle;
using CT::Battle::BattleLimits;
using CT::Battle::BattleObservation;
using CT::Battle::BattleOptions;
using CT::Battle::BattleOutcome;
using CT::Battle::BattleParticipantInfo;
using CT::Battle::BattleSession;
using CT::Battle::FieldBattleHandover;
using CT::Campaign::CampaignLifecycle;
using CT::Campaign::CampaignOptions;
using CT::Campaign::CampaignSession;
using CT::Content::ContentID;
using CT::Content::ContentOperation;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::PackageCatalog;
using CT::Content::PackageDependency;
using CT::Content::ResolvedContent;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Scripting::CapabilityGrant;
using CT::Scripting::RuleHookLimits;

constexpr std::string_view CTRoot = CT_M8_CT_ROOT;
constexpr std::string_view CivicRoot = CT_M8_CIVIC_ROOT;
constexpr std::string_view PresentationRoot = CT_M7_CAMPAIGN_ROOT;
constexpr std::string_view CTCampaign = "battle.ct:campaign.definition/skirmish";
constexpr std::string_view CTProvider = "battle.ct:battle.profile/ct_compat";
constexpr std::string_view CTEncounter = "battle.ct:battle.encounter/skirmish";
constexpr std::string_view CTScript = "battle.ct:script.definition/rules";
constexpr std::string_view CivicCampaign = "battle.civic:campaign.definition/council";
constexpr std::string_view CivicProvider = "battle.civic:battle.profile/civic_round";
constexpr std::string_view CivicEncounter = "battle.civic:battle.encounter/council";
constexpr std::string_view CivicScript = "battle.civic:script.definition/rules";

Status ParseID(std::string_view text, ContentID& out)
{
  return ContentID::Parse(text, out);
}

Status LoadContent(const std::filesystem::path& root, std::string_view campaignText,
                   std::shared_ptr<const ResolvedContent>& resolved, CT::ContentIO::AuthoredContentSet& set)
{
  Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, set);
  if (!status)
    return status;
  ContentID campaign;
  status = ParseID(campaignText, campaign);
  if (!status)
    return status;
  return CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaign, resolved);
}

BattleOptions MakeBattleOptions(const CT::ContentIO::AuthoredContentSet& set, std::string_view scriptText,
                                bool trace = false)
{
  BattleOptions options;
  options.seed = 7;
  options.enableTrace = trace;
  options.scriptSources = set.scriptSources;
  ContentID script;
  (void)ParseID(scriptText, script);
  options.scriptGrants.push_back(CapabilityGrant{script, {"rules.hook"}});
  return options;
}

Status CreateBattle(const std::shared_ptr<const ResolvedContent>& resolved,
                    const CT::ContentIO::AuthoredContentSet& set, std::string_view providerText,
                    std::string_view encounterText, std::string_view scriptText, std::unique_ptr<BattleSession>& out,
                    BattleOptions* optionsOverride = nullptr)
{
  ContentID provider;
  ContentID encounter;
  Status status = ParseID(providerText, provider);
  if (!status)
    return status;
  status = ParseID(encounterText, encounter);
  if (!status)
    return status;
  BattleOptions options = optionsOverride != nullptr ? *optionsOverride : MakeBattleOptions(set, scriptText);
  return BattleSession::Create(resolved, provider, encounter, std::move(options), out);
}

const BattleParticipantInfo* FindSlot(const std::vector<BattleParticipantInfo>& participants, std::string_view slot)
{
  for (const auto& participant : participants)
    if (participant.slot == slot)
      return &participant;
  return nullptr;
}

std::optional<std::int64_t> AttributeValue(const BattleParticipantInfo& participant, std::string_view localName)
{
  for (const auto& attribute : participant.attributes)
    if (attribute.id.LocalName().Value() == localName)
      return attribute.value;
  return std::nullopt;
}

bool DriveManual(BattleSession& session, std::size_t maxTicks)
{
  for (std::size_t step = 0; step < maxTicks && session.Lifecycle() == BattleLifecycle::Active; ++step)
  {
    const auto participants = session.Participants();
    for (const auto& participant : participants)
    {
      if (!participant.alive || participant.controller != CT::Content::BattleController::Manual ||
          participant.actionPending)
        continue;
      for (const auto& action : participant.actions)
        if (session.SubmitAction(participant.handle, action))
          break;
    }
    if (auto status = session.AdvanceTick(); !status.IsOk())
      return false;
  }
  return session.Lifecycle() == BattleLifecycle::Completed;
}

bool HasObservation(const BattleSession& session, std::string_view kind, std::string_view subject = {})
{
  for (const auto& observation : session.Observations())
    if (observation.kind == kind && (subject.empty() || observation.subject == subject))
      return true;
  return false;
}

std::filesystem::path CopyCTRoot(const TemporaryDirectory& temp)
{
  CopyTree(std::filesystem::path(CTRoot), temp.path);
  return temp.path;
}

bool TestCTProfileLifecycleOwnershipAndActions()
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(std::filesystem::path(CTRoot), CTCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, session));
  TEST_CHECK(session->Lifecycle() == BattleLifecycle::Active);
  TEST_CHECK(session->ProviderID().Canonical() == CTProvider);
  TEST_CHECK(session->ProviderVersion() == 1u);
  TEST_CHECK(session->ProviderTag() == "ct_like");
  TEST_CHECK(session->ParticipantCount() == 4u);
  TEST_CHECK(session->Profile().playerTeam == "party");
  const auto initial = session->Participants();
  const BattleParticipantInfo* hero = FindSlot(initial, "hero");
  TEST_CHECK(hero != nullptr);
  TEST_CHECK(hero->handle.Valid());
  TEST_CHECK(hero->attributes.size() == 6u);
  TEST_CHECK(AttributeValue(*hero, "hp") == std::optional<std::int64_t>(40));
  TEST_CHECK(AttributeValue(*hero, "mp") == std::optional<std::int64_t>(36));
  TEST_CHECK(hero->equipment.size() == 1u);
  TEST_CHECK(hero->actions.size() == 3u);
  const BattleParticipantInfo* healer = FindSlot(initial, "healer");
  TEST_CHECK(healer != nullptr);
  const BattleParticipantInfo* imp = FindSlot(initial, "imp1");
  TEST_CHECK(imp != nullptr);
  const BattleParticipantInfo* imp2 = FindSlot(initial, "imp2");
  TEST_CHECK(imp2 != nullptr);
  for (const auto& attribute : hero->attributes)
    TEST_CHECK(attribute.value >= 0);
  TEST_CHECK(imp->controller == CT::Content::BattleController::Enemy);

  // Foreign and invalid handles are rejected by the session's entity ownership check.
  std::unique_ptr<BattleSession> other;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, other));
  const auto otherParticipants = other->Participants();
  ContentID strike;
  TEST_OK(ParseID("battle.ct:battle.action/strike", strike));
  TEST_ERROR(session->SubmitAction(otherParticipants.front().handle, strike), ErrorCategory::Validation,
             "battle.invalid_participant");
  TEST_ERROR(session->SubmitAction(CT::Sim::EntityID{}, strike), ErrorCategory::Validation,
             "battle.invalid_participant");
  TEST_ERROR(session->SubmitAction(imp->handle, strike), ErrorCategory::Refused, "battle.invalid_decision");
  TEST_ERROR(session->CancelAction(hero->handle), ErrorCategory::Validation, "battle.no_pending_action");

  // Pending ownership and cancellation.
  TEST_OK(session->SubmitAction(hero->handle, strike));
  auto pendingView = session->Participant(hero->handle);
  TEST_CHECK(pendingView.has_value() && pendingView->actionPending);
  TEST_CHECK(pendingView->pendingAction == std::optional<ContentID>(strike));
  TEST_ERROR(session->SubmitAction(hero->handle, strike), ErrorCategory::Validation, "battle.action_already_pending");
  TEST_OK(session->CancelAction(hero->handle));
  TEST_CHECK(!session->Participant(hero->handle)->actionPending);
  TEST_CHECK(session->Tick() == 0u);

  // Equipment eligibility and derived effects are native validated mutations.
  ContentID vest;
  TEST_OK(ParseID("battle.ct:battle.equipment/vest", vest));
  TEST_ERROR(session->Equip(imp->handle, vest), ErrorCategory::Validation, "battle.ineligible_equipment");
  TEST_OK(session->Equip(hero->handle, vest));
  auto equipped = session->Participant(hero->handle);
  TEST_CHECK(equipped->equipment.size() == 2u);

  // Movement policy acceptance, refusal and bounded plane overflow.
  TEST_OK(session->RequestMove(hero->handle, 1, 1));
  TEST_ERROR(session->RequestMove(hero->handle, 3, 0), ErrorCategory::Refused, "battle.movement_refused");
  TEST_ERROR(session->RequestMove(hero->handle, 1000000, 0), ErrorCategory::Validation, "battle.invalid_movement");
  const auto moved = session->Participant(hero->handle);
  TEST_CHECK(moved->x == 1 && moved->y == 1);

  // Venom applies a periodic status with deterministic expiry and damage.
  ContentID venom;
  ContentID mend;
  TEST_OK(ParseID("battle.ct:battle.action/venom", venom));
  TEST_OK(ParseID("battle.ct:battle.action/mend", mend));
  TEST_OK(session->SubmitAction(healer->handle, venom, imp2->handle));
  bool applied = false;
  bool expired = false;
  for (std::size_t step = 0; step < 60 && session->Lifecycle() == BattleLifecycle::Active; ++step)
  {
    for (const auto& participant : session->Participants())
      if (participant.alive && participant.controller == CT::Content::BattleController::Manual &&
          !participant.actionPending && participant.slot != "healer")
        (void)session->SubmitAction(participant.handle, mend, participant.handle);
    if (auto status = session->AdvanceTick(); !status.IsOk())
    {
      TEST_CHECK(status.IsOk());
      break;
    }
    const auto view = session->Participant(imp2->handle);
    if (view.has_value() && !view->statuses.empty())
      applied = true;
    if (HasObservation(*session, "battle.status_expired", "imp2"))
      expired = true;
    if (applied && expired)
      break;
  }
  TEST_CHECK(applied);
  TEST_CHECK(expired);
  TEST_CHECK(HasObservation(*session, "battle.resource_changed", "imp2"));
  TEST_CHECK(HasObservation(*session, "battle.target_selected", "healer"));
  TEST_CHECK(session->HookStats().capabilities == CT::Scripting::CapabilityBit(CT::Scripting::Capability::RulesHook));
  TEST_CHECK(session->HookStats().invocations > 0u);
  TEST_CHECK(session->HookStats().vmMemoryBytes > 0u);

  // Complete battle deterministically and verify terminal action refusal.
  TEST_CHECK(DriveManual(*session, 100));
  TEST_CHECK(session->Lifecycle() == BattleLifecycle::Completed);
  TEST_CHECK(session->Outcome().has_value());
  TEST_CHECK(session->Outcome()->outcome == "victory");
  TEST_CHECK(session->Outcome()->success);
  TEST_CHECK(session->Outcome()->battleToken.rfind("bt-7-", 0) == 0u);
  TEST_CHECK(session->Outcome()->rewards.size() == 2u);
  TEST_CHECK(session->Outcome()->rewards[0].token == "xp");
  TEST_CHECK(session->Outcome()->rewards[0].amount == 10);
  TEST_CHECK(session->Outcome()->rewards[1].token == "gold");
  TEST_CHECK(session->Outcome()->rewards[1].amount == 5);
  TEST_CHECK(session->Outcome()->consequences.size() == 1u);
  TEST_CHECK(session->Outcome()->consequences[0].token == "cleared");
  TEST_CHECK(session->Outcome()->consequences[0].value);
  TEST_CHECK(session->Outcome()->progression.size() == 2u);
  TEST_ERROR(session->AdvanceTick(), ErrorCategory::Refused, "battle.not_active");
  TEST_ERROR(session->SubmitAction(hero->handle, strike), ErrorCategory::Refused, "battle.not_active");
  TEST_CHECK(HasObservation(*session, "battle.completed", "victory"));
  TEST_CHECK(HasObservation(*session, "battle.rng_draw"));
  TEST_CHECK(HasObservation(*session, "battle.reward", "xp"));
  TEST_CHECK(HasObservation(*session, "battle.consequence", "cleared"));

  // Independent session with same seed is isolated and produces identical semantic output.
  TEST_CHECK(DriveManual(*other, 100));
  std::unique_ptr<BattleSession> repeat;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, repeat));
  TEST_CHECK(DriveManual(*repeat, 100));
  TEST_CHECK(repeat->SemanticFingerprint() == other->SemanticFingerprint());
  TEST_CHECK(repeat->SemanticText() == other->SemanticText());
  TEST_CHECK(repeat->Outcome() == other->Outcome());
  TEST_CHECK(other->SemanticText() != session->SemanticText());
  return true;
}

bool TestTraceInvarianceAndRNGIsolation()
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(std::filesystem::path(CTRoot), CTCampaign, resolved, set));
  std::unique_ptr<BattleSession> plain;
  std::unique_ptr<BattleSession> traced;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, plain));
  BattleOptions tracedOptions = MakeBattleOptions(set, CTScript, true);
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, traced, &tracedOptions));
  std::unique_ptr<BattleSession> differentSeed;
  BattleOptions otherOptions = MakeBattleOptions(set, CTScript, false);
  otherOptions.seed = 8;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, differentSeed, &otherOptions));
  TEST_CHECK(DriveManual(*plain, 100));
  TEST_CHECK(DriveManual(*traced, 100));
  TEST_CHECK(DriveManual(*differentSeed, 100));
  TEST_CHECK(plain->SemanticText() == traced->SemanticText());
  TEST_CHECK(plain->SemanticFingerprint() == traced->SemanticFingerprint());
  TEST_CHECK(plain->Outcome() == traced->Outcome());
  TEST_CHECK(differentSeed->Outcome()->battleToken != plain->Outcome()->battleToken);
  TEST_CHECK(plain->Simulation().CurrentTick() == traced->Simulation().CurrentTick());
  const auto traceEnabled = plain->ConfigureTrace(true, 32);
  TEST_OK(traceEnabled);
  TEST_CHECK(DriveManual(*plain, 100));
  TEST_CHECK(plain->SemanticFingerprint() == traced->SemanticFingerprint());
  // Battle RNG stream is named and isolated from campaign-level stream names.
  bool hasBattleStream = false;
  for (const auto& stream : plain->Simulation().RNG().Capture())
    if (stream.name == "battle")
      hasBattleStream = true;
  TEST_CHECK(hasBattleStream);
  TEST_CHECK(plain->Simulation().RNG().StreamCount() == 1u);
  return true;
}

bool TestCivicProfileMateriallyDifferent()
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(std::filesystem::path(CivicRoot), CivicCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(CreateBattle(resolved, set, CivicProvider, CivicEncounter, CivicScript, session));
  TEST_CHECK(session->ProviderTag() == "civic_round");
  TEST_CHECK(session->Profile().scheduling == CT::Content::BattleScheduling::Round);
  TEST_CHECK(session->ParticipantCount() == 5u);
  const auto participants = session->Participants();
  TEST_CHECK(AttributeValue(participants.front(), "vitality").has_value());
  for (const auto& attribute : participants.front().attributes)
    TEST_CHECK(attribute.id.LocalName().Value() != "hp");
  TEST_CHECK(session->Round() == 0u);
  const BattleParticipantInfo* speaker = FindSlot(participants, "speaker");
  const BattleParticipantInfo* heckler2 = FindSlot(participants, "heckler2");
  TEST_CHECK(speaker != nullptr && heckler2 != nullptr);
  ContentID sabotage;
  TEST_OK(ParseID("battle.civic:battle.action/sabotage", sabotage));
  TEST_OK(session->SubmitAction(speaker->handle, sabotage, heckler2->handle));
  TEST_CHECK(DriveManual(*session, 40));
  TEST_CHECK(session->Lifecycle() == BattleLifecycle::Completed);
  TEST_CHECK(session->Outcome()->outcome == "passed");
  TEST_CHECK(session->Outcome()->success);
  TEST_CHECK(session->Round() >= 1u);
  TEST_CHECK(session->Outcome()->rewards.size() == 1u);
  TEST_CHECK(session->Outcome()->rewards[0].amount == 63);
  TEST_CHECK(session->Outcome()->consequences[0].token == "motion");
  TEST_CHECK(session->Outcome()->progression.size() == 3u);
  TEST_CHECK(HasObservation(*session, "battle.round"));
  TEST_CHECK(HasObservation(*session, "battle.status_changed"));
  TEST_CHECK(HasObservation(*session, "battle.status_expired"));
  TEST_CHECK(HasObservation(*session, "battle.rng_draw"));
  TEST_CHECK(session->Outcome()->battleToken.rfind("bt-7-", 0) == 0u);
  TEST_CHECK(session->SemanticFingerprint() != 0u);
  return true;
}

bool TestFailuresSecurityAndResourceBudgets()
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(std::filesystem::path(CTRoot), CTCampaign, resolved, set));
  ContentID provider;
  ContentID encounter;
  ContentID missing;
  TEST_OK(ParseID(CTProvider, provider));
  TEST_OK(ParseID(CTEncounter, encounter));
  TEST_OK(ParseID("battle.ct:battle.profile/missing", missing));
  std::unique_ptr<BattleSession> session;
  BattleOptions options = MakeBattleOptions(set, CTScript);
  TEST_ERROR(BattleSession::Create(resolved, missing, encounter, options, session), ErrorCategory::Validation,
             "battle.provider_missing");
  TEST_CHECK(session == nullptr);

  BattleOptions noGrant = MakeBattleOptions(set, CTScript);
  noGrant.scriptGrants.clear();
  TEST_ERROR(BattleSession::Create(resolved, provider, encounter, noGrant, session), ErrorCategory::Validation,
             "script.missing_capability");

  BattleOptions lowParticipants = MakeBattleOptions(set, CTScript);
  lowParticipants.limits.maxParticipants = 2;
  TEST_ERROR(BattleSession::Create(resolved, provider, encounter, lowParticipants, session),
             ErrorCategory::ResourceExhausted, "battle.limit_exceeded");

  BattleOptions lowHooks = MakeBattleOptions(set, CTScript);
  lowHooks.hookLimits.maxHookCalls = 2;
  Status hookStatus = BattleSession::Create(resolved, provider, encounter, lowHooks, session);
  TEST_CHECK(!hookStatus.IsOk());
  TEST_CHECK(hookStatus.Diagnostics().front().code == "script.hook_call_budget_exhausted");
  TEST_CHECK(hookStatus.Diagnostics().front().category == ErrorCategory::ResourceExhausted);
  BattleOptions lowTickHooks = MakeBattleOptions(set, CTScript);
  lowTickHooks.limits.maxHookCallsPerTick = 2;
  TEST_ERROR(BattleSession::Create(resolved, provider, encounter, lowTickHooks, session),
             ErrorCategory::ResourceExhausted, "battle.hook_call_limit_exceeded");

  TEST_OK(BattleSession::Create(resolved, provider, encounter, options, session));
  BattleOptions lowPending = MakeBattleOptions(set, CTScript);
  lowPending.limits.maxPendingActions = 1;
  std::unique_ptr<BattleSession> pendingSession;
  TEST_OK(BattleSession::Create(resolved, provider, encounter, lowPending, pendingSession));
  const auto participants = pendingSession->Participants();
  ContentID strike;
  TEST_OK(ParseID("battle.ct:battle.action/strike", strike));
  TEST_OK(pendingSession->SubmitAction(participants[0].handle, strike));
  TEST_ERROR(pendingSession->SubmitAction(participants[1].handle, strike), ErrorCategory::ResourceExhausted,
             "battle.limit_exceeded");

  // Invalid target preconditions leave state unchanged.
  const auto sessionParticipants = session->Participants();
  TEST_ERROR(session->SubmitAction(sessionParticipants[0].handle, strike, sessionParticipants[0].handle),
             ErrorCategory::Validation, "battle.invalid_target");
  TEST_ERROR(session->SubmitAction(sessionParticipants[0].handle, strike, CT::Sim::EntityID{}),
             ErrorCategory::Validation, "battle.invalid_target");

  // Script runtime failure and malformed authored hook binding are rejected explicitly.
  auto brokenOptions = options;
  for (auto& source : brokenOptions.scriptSources)
    if (source.path == "scripts/rules.luau")
      source.text =
        ReplaceOnce(source.text, "function resolve_action(input)", "function resolve_action(input) error(\"boom\")");
  std::unique_ptr<BattleSession> brokenSession;
  Status broken = BattleSession::Create(resolved, provider, encounter, brokenOptions, brokenSession);
  if (!broken.IsOk())
  {
    TEST_CHECK(broken.Diagnostics().front().code.rfind("script.", 0) == 0u);
  }
  else
  {
    auto brokenParticipants = brokenSession->Participants();
    TEST_OK(brokenSession->SubmitAction(brokenParticipants[0].handle, strike, brokenParticipants[2].handle));
    bool failed = false;
    for (std::size_t step = 0; step < 30 && !failed; ++step)
    {
      broken = brokenSession->AdvanceTick();
      if (!broken.IsOk())
      {
        failed = true;
        TEST_CHECK(broken.Diagnostics().front().code.rfind("script.", 0) == 0u);
      }
    }
    TEST_CHECK(failed);
  }

  // Consolidated pure-rule sandbox keeps restricted globals and RNG unavailable.
  {
    auto sandboxOptions = options;
    const std::string probe =
      "if os ~= nil or debug ~= nil or print ~= nil or load ~= nil or loadstring ~= nil or dofile ~= nil or "
      "loadfile ~= nil or require ~= nil or collectgarbage ~= nil or getfenv ~= nil or setfenv ~= nil or "
      "newproxy ~= nil or module ~= nil then error(\"sandbox global leaked\") end\n"
      "if math.random ~= nil or math.randomseed ~= nil or math.noise ~= nil then error(\"rng leaked\") end\n"
      "if host ~= nil then error(\"host table leaked\") end\n";
    bool patched = false;
    for (auto& source : sandboxOptions.scriptSources)
      if (source.path == "scripts/rules.luau")
      {
        source.text = probe + source.text;
        patched = true;
      }
    TEST_CHECK(patched);
    std::unique_ptr<BattleSession> sandboxSession;
    TEST_OK(BattleSession::Create(resolved, provider, encounter, sandboxOptions, sandboxSession));
    TEST_CHECK(sandboxSession != nullptr);
  }
  {
    BattleOptions lowMemory = MakeBattleOptions(set, CTScript);
    lowMemory.hookLimits.execution.maxMemoryBytes = 4096;
    std::unique_ptr<BattleSession> memorySession;
    TEST_ERROR(BattleSession::Create(resolved, provider, encounter, lowMemory, memorySession),
               ErrorCategory::ResourceExhausted, "script.memory_budget_exhausted");
  }

  TemporaryDirectory badTemp("ct_m8_battle", "bad_hook");
  CopyTree(std::filesystem::path(CTRoot), badTemp.path);
  std::filesystem::path pkgPath = badTemp.path / "battle_ct_slice.ctpkg";
  const std::string badPkg =
    ReplaceOnce(ReadText(pkgPath), "hook reward_calculate reward_calculate", "hook reward_calculate missing_fn");
  TEST_CHECK(!badPkg.empty());
  WriteText(pkgPath, badPkg);
  CT::ContentIO::AuthoredContentSet badSet;
  std::shared_ptr<const ResolvedContent> badResolved;
  Status contentStatus = LoadContent(badTemp.path, CTCampaign, badResolved, badSet);
  TEST_OK(contentStatus);
  std::unique_ptr<BattleSession> badSession;
  TEST_ERROR(CreateBattle(badResolved, badSet, CTProvider, CTEncounter, CTScript, badSession),
             ErrorCategory::Validation, "battle.hook_function_missing");

  // Authored party active-member policy is enforced at battle activation.
  TemporaryDirectory partyTemp("ct_m8_battle", "party_limit");
  CopyTree(std::filesystem::path(CTRoot), partyTemp.path);
  std::filesystem::path partyPkgPath = partyTemp.path / "battle_ct_slice.ctpkg";
  const std::string partyPkg = ReplaceOnce(ReadText(partyPkgPath), "party_max_active 3", "party_max_active 1");
  TEST_CHECK(!partyPkg.empty());
  WriteText(partyPkgPath, partyPkg);
  CT::ContentIO::AuthoredContentSet partySet;
  std::shared_ptr<const ResolvedContent> partyResolved;
  TEST_OK(LoadContent(partyTemp.path, CTCampaign, partyResolved, partySet));
  std::unique_ptr<BattleSession> partySession;
  TEST_ERROR(CreateBattle(partyResolved, partySet, CTProvider, CTEncounter, CTScript, partySession),
             ErrorCategory::Validation, "battle.party_limit_exceeded");

  // Structurally malformed authored definition is rejected during content resolution.
  TemporaryDirectory malformed("ct_m8_battle", "malformed");
  CopyTree(std::filesystem::path(CTRoot), malformed.path);
  std::filesystem::path malformedPath = malformed.path / "battle_ct_slice.ctpkg";
  const std::string malformedPkg =
    ReplaceOnce(ReadText(malformedPath), "range 0 9999\n    initial 40", "range 90 10\n    initial 40");
  TEST_CHECK(!malformedPkg.empty());
  WriteText(malformedPath, malformedPkg);
  CT::ContentIO::AuthoredContentSet malformedSet;
  std::shared_ptr<const ResolvedContent> malformedResolved;
  TEST_CHECK(!LoadContent(malformed.path, CTCampaign, malformedResolved, malformedSet).IsOk());
  return true;
}

bool TestCampaignOutcomeDuplicateAndHandover()
{
  TemporaryDirectory temp("ct_m8_battle", "handover");
  CopyTree(std::filesystem::path(CTRoot), temp.path);
  std::filesystem::path pkgPath = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = ReadText(pkgPath);
  pkg = ReplaceOnce(pkg, "  initial_flag battle.ct:campaign.flag/cleared false\nend",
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
  pkg = ReplaceOnce(pkg, "definition battle.ct:script.definition/rules",
                    world + "definition battle.ct:script.definition/rules");
  pkg = ReplaceOnce(pkg, "progression_xp_per_level 100", "progression_xp_per_level 5");
  TEST_CHECK(!pkg.empty());
  WriteText(pkgPath, pkg);

  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(temp.path, CTCampaign, resolved, set));
  CampaignOptions options;
  options.scriptSources = set.scriptSources;
  ContentID script;
  TEST_OK(ParseID(CTScript, script));
  options.scriptGrants.push_back(CapabilityGrant{script, {"rules.hook"}});
  ContentID campaign;
  TEST_OK(ParseID(CTCampaign, campaign));
  ContentID provider;
  ContentID encounter;
  TEST_OK(ParseID(CTProvider, provider));
  TEST_OK(ParseID(CTEncounter, encounter));
  std::unique_ptr<CampaignSession> campaignSession;
  TEST_OK(CampaignSession::Create(resolved, campaign, 9, campaignSession, options));
  TEST_CHECK(campaignSession->Lifecycle() == CampaignLifecycle::Active);
  TEST_CHECK(campaignSession->FieldRuntime() != nullptr);

  FieldBattleHandover handover;
  TEST_OK(campaignSession->BeginBattleHandover(provider, encounter, 11, handover));
  TEST_CHECK(campaignSession->BattleHandoverActive());
  TEST_CHECK(handover.provider.Canonical() == CTProvider);
  TEST_CHECK(handover.encounter.Canonical() == CTEncounter);
  TEST_CHECK(handover.seed == 11u);
  TEST_CHECK(handover.suspendedFieldActors >= 1u);
  TEST_ERROR(campaignSession->BeginBattleHandover(provider, encounter, 11, handover), ErrorCategory::Refused,
             "campaign.battle_active");
  TEST_ERROR(campaignSession->SubmitInput("anything"), ErrorCategory::Refused, "campaign.battle_active");
  TEST_ERROR(campaignSession->Advance(), ErrorCategory::Refused, "campaign.battle_active");
  TEST_ERROR(campaignSession->PrepareFieldMove(CT::Content::FieldDirection::East), ErrorCategory::Refused,
             "campaign.battle_active");
  CT::Campaign::CampaignSessionSnapshot snapshot;
  TEST_ERROR(campaignSession->Snapshot(snapshot), ErrorCategory::Refused, "campaign.battle_active");

  // Run the battle against the same resolved content while field stays suspended.
  BattleOptions battleOpts = MakeBattleOptions(set, CTScript);
  battleOpts.seed = 11;
  std::unique_ptr<BattleSession> battle;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, battle, &battleOpts));
  const auto before = campaignSession->FieldRuntime()->ActivePlaceName();
  TEST_CHECK(DriveManual(*battle, 100));
  TEST_CHECK(battle->Lifecycle() == BattleLifecycle::Completed);
  TEST_OK(campaignSession->FinishBattleHandover(*battle->Outcome()));
  TEST_CHECK(!campaignSession->BattleHandoverActive());
  TEST_CHECK(campaignSession->FieldRuntime()->ActivePlaceName() == before);
  std::int64_t xp = 0;
  std::int64_t gold = 0;
  ContentID xpID;
  ContentID goldID;
  TEST_OK(ParseID("battle.ct:campaign.counter/xp", xpID));
  TEST_OK(ParseID("battle.ct:campaign.counter/gold", goldID));
  TEST_OK(campaignSession->Counter(xpID, xp));
  TEST_OK(campaignSession->Counter(goldID, gold));
  TEST_CHECK(xp == 10 && gold == 5);
  TEST_CHECK(campaignSession->BattleCampaignState().appliedOutcomes.size() == 1u);
  TEST_CHECK(campaignSession->BattleCampaignState().roster.size() >= 2u);
  bool levelled = false;
  for (const auto& entry : campaignSession->BattleCampaignState().roster)
    if (entry.experience == 10 && entry.level == 3)
      levelled = true;
  TEST_CHECK(levelled);
  TEST_ERROR(campaignSession->ApplyBattleOutcome(*battle->Outcome()), ErrorCategory::Refused,
             "campaign.battle_outcome_applied");
  TEST_ERROR(campaignSession->FinishBattleHandover(*battle->Outcome()), ErrorCategory::Refused,
             "campaign.no_battle_handover");
  TEST_OK(campaignSession->Advance());
  return true;
}

bool TestContentReplacementAndAuthoredChangesWithoutRebuild()
{
  // Explicit typed replacement of a battle profile through the content composition pipeline.
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(std::filesystem::path(CTRoot), CTCampaign, resolved, set));
  ContentID provider;
  TEST_OK(ParseID(CTProvider, provider));
  const auto* baseProfile = std::get_if<CT::Content::BattleProfileDefinition>(resolved->Find(provider));
  TEST_CHECK(baseProfile != nullptr);
  CT::Content::BattleProfileReplacement replacement;
  replacement.profile = *baseProfile;
  TEST_CHECK(!replacement.profile.encounters.empty());
  TEST_CHECK(!replacement.profile.encounters[0].rewards.empty());
  replacement.profile.encounters[0].rewards[0].base = 77;
  ContentPackage patch;
  TEST_OK(CT::Content::ParsePackageID("battle_ct_override", patch.id));
  TEST_OK(CT::Content::PackageVersion::Parse("1.0.0", patch.version));
  TEST_OK(CT::Content::ParseContributorID("m8_tests", patch.contributor));
  TEST_OK(CT::Content::ParseContentNamespace("battle.override", patch.ownedNamespaces.emplace_back()));
  CT::Content::VersionConstraint constraint;
  TEST_OK(CT::Content::ParseVersionConstraint(">=1.0.0", constraint));
  patch.dependencies.push_back(PackageDependency{set.files.front().package.id, constraint, false});
  patch.operations.push_back(ContentOperation{provider, replacement});
  PackageCatalog catalog = set.catalog;
  TEST_OK(catalog.Add(patch));
  ContentProfile profile;
  profile.name = "battle_override_profile";
  profile.packages.push_back(patch.id);
  std::shared_ptr<const ResolvedContent> replaced;
  TEST_OK(CT::Content::ResolveContent(catalog, profile, replaced));
  TEST_CHECK(replaced != nullptr);
  std::unique_ptr<BattleSession> replacedSession;
  TEST_OK(CreateBattle(replaced, set, CTProvider, CTEncounter, CTScript, replacedSession));
  TEST_CHECK(DriveManual(*replacedSession, 100));
  TEST_CHECK(replacedSession->Outcome()->rewards[0].amount == 77);
  const auto* changed = std::get_if<CT::Content::BattleProfileDefinition>(replaced->Find(provider));
  TEST_CHECK(changed != nullptr && changed->encounters[0].rewards[0].base == 77);
  const auto* provenance = replaced->Provenance(provider);
  TEST_CHECK(provenance != nullptr);
  TEST_CHECK(provenance->history.back().operation == CT::Content::CompositionHistoryOperation::Replace);

  // Five independent authored changes exercised with the unchanged executable.
  TemporaryDirectory temp("ct_m8_battle", "authored_changes");
  std::filesystem::path root = CopyCTRoot(temp);
  std::filesystem::path pkgPath = root / "battle_ct_slice.ctpkg";
  std::string pkg = ReadText(pkgPath);
  pkg = ReplaceOnce(pkg, "scheduling atb", "scheduling round");
  pkg = ReplaceOnce(pkg, "    roll 4\n    move 0 0",
                    "    roll 4\n    status battle.ct:battle.status/poison 5\n    move 0 0");
  pkg = ReplaceOnce(pkg, "    attribute battle.ct:battle.attribute/hp 40",
                    "    attribute battle.ct:battle.attribute/hp 41");
  pkg = ReplaceOnce(
    pkg, "    attribute battle.ct:battle.attribute/mp 36\n    attribute battle.ct:battle.attribute/attack 12",
    "    attribute battle.ct:battle.attribute/mp 99\n    attribute battle.ct:battle.attribute/attack 12");
  pkg = ReplaceOnce(
    pkg, "  character battle.ct:battle.character/hero",
    "  action battle.ct:battle.action/volley\n    label \"Volley\"\n    target all_enemies\n    cost "
    "battle.ct:battle.attribute/mp 1\n    roll 0\n    move 0 0\n  end\n\n  character battle.ct:battle.character/hero");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge\n    action "
                    "battle.ct:battle.action/volley");
  TEST_CHECK(!pkg.empty());
  WriteText(pkgPath, pkg);
  std::filesystem::path scriptPath = root / "scripts" / "rules.luau";
  std::string script = ReadText(scriptPath);
  script =
    ReplaceOnce(script, "local amount = math.max(1, input.a_attack - math.floor(input.t_defense / 2) + input.roll - 2)",
                "local amount = math.max(1, input.a_attack - math.floor(input.t_defense / 2) + input.roll + 20)");
  script = ReplaceOnce(
    script, "  elseif name == \"venom\" then",
    "  elseif name == \"volley\" then\n    delta(out, input, \"t_\", \"hp\", -3)\n  elseif name == \"venom\" then");
  TEST_CHECK(!script.empty());
  WriteText(scriptPath, script);

  CT::ContentIO::AuthoredContentSet changedSet;
  std::shared_ptr<const ResolvedContent> changedResolved;
  TEST_OK(LoadContent(root, CTCampaign, changedResolved, changedSet));
  std::unique_ptr<BattleSession> changedSession;
  TEST_OK(CreateBattle(changedResolved, changedSet, CTProvider, CTEncounter, CTScript, changedSession));
  TEST_CHECK(changedSession->Profile().scheduling == CT::Content::BattleScheduling::Round);
  const auto initial = changedSession->Participants();
  const BattleParticipantInfo* hero = FindSlot(initial, "hero");
  TEST_CHECK(hero != nullptr);
  TEST_CHECK(AttributeValue(*hero, "hp") == std::optional<std::int64_t>(41));
  TEST_CHECK(AttributeValue(*hero, "mp") == std::optional<std::int64_t>(99));
  // Multi-target all_enemies action resolves against every living opponent.
  ContentID volley;
  TEST_OK(ParseID("battle.ct:battle.action/volley", volley));
  TEST_OK(changedSession->SubmitAction(hero->handle, volley));
  TEST_OK(changedSession->AdvanceTick());
  const auto afterVolley = changedSession->Participants();
  const BattleParticipantInfo* volleyImp1 = FindSlot(afterVolley, "imp1");
  const BattleParticipantInfo* volleyImp2 = FindSlot(afterVolley, "imp2");
  TEST_CHECK(volleyImp1 != nullptr && AttributeValue(*volleyImp1, "hp") == std::optional<std::int64_t>(21));
  TEST_CHECK(volleyImp2 != nullptr && AttributeValue(*volleyImp2, "hp") == std::optional<std::int64_t>(21));
  TEST_CHECK(DriveManual(*changedSession, 40));
  TEST_CHECK(changedSession->Lifecycle() == BattleLifecycle::Completed);
  TEST_CHECK(changedSession->Round() >= 1u);
  TEST_CHECK(HasObservation(*changedSession, "battle.status_changed"));
  TEST_CHECK(HasObservation(*changedSession, "battle.round"));
  bool sawPoisonFive = false;
  for (const auto& observation : changedSession->Observations())
    if (observation.kind == "battle.status_changed" && observation.subject.find("imp") != std::string::npos &&
        observation.value == 5)
      sawPoisonFive = true;
  TEST_CHECK(sawPoisonFive);
  // Higher damage changes both the action outcome and the recorded semantic fingerprint.
  std::unique_ptr<BattleSession> original;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, original));
  TEST_CHECK(DriveManual(*original, 100));
  TEST_CHECK(changedSession->SemanticFingerprint() != original->SemanticFingerprint());

  // Unauthorized script operation (unmediated host RNG) is refused before activation.
  TemporaryDirectory denied("ct_m8_battle", "unauthorized");
  std::filesystem::path deniedRoot = CopyCTRoot(denied);
  std::filesystem::path deniedScriptPath = deniedRoot / "scripts" / "rules.luau";
  std::string deniedScript = ReadText(deniedScriptPath);
  deniedScript = ReplaceOnce(deniedScript, "function initialize(input)\n  return math.floor(input.a_speed / 2)\nend",
                             "function initialize(input)\n  return host.random(10)\nend");
  TEST_CHECK(!deniedScript.empty());
  WriteText(deniedScriptPath, deniedScript);
  CT::ContentIO::AuthoredContentSet deniedSet;
  std::shared_ptr<const ResolvedContent> deniedResolved;
  TEST_OK(LoadContent(deniedRoot, CTCampaign, deniedResolved, deniedSet));
  std::unique_ptr<BattleSession> deniedSession;
  Status deniedStatus = CreateBattle(deniedResolved, deniedSet, CTProvider, CTEncounter, CTScript, deniedSession);
  TEST_CHECK(!deniedStatus.IsOk());
  TEST_CHECK(deniedStatus.Diagnostics().front().code.rfind("script.", 0) == 0u);
  return true;
}

bool TestDynamicCapacityGrowth()
{
  TemporaryDirectory temp("ct_m8_battle", "capacity");
  std::filesystem::path root = CopyCTRoot(temp);
  std::filesystem::path pkgPath = root / "battle_ct_slice.ctpkg";
  std::string pkg = ReadText(pkgPath);
  const std::string originalEncounter = R"(    participant hero battle.ct:battle.character/hero party manual 0 0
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
  pkg = ReplaceOnce(pkg, originalEncounter, generated);
  pkg = ReplaceOnce(pkg, "party_max_active 3", "party_max_active 64");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    action "
                    "battle.ct:battle.action/lunge");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/mend",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    action "
                    "battle.ct:battle.action/mend");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    slot weapon\n    tag hostile",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n    slot "
                    "weapon\n    tag hostile");
  TEST_CHECK(!pkg.empty());
  WriteText(pkgPath, pkg);
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  TEST_OK(LoadContent(root, CTCampaign, resolved, set));
  std::unique_ptr<BattleSession> session;
  TEST_OK(CreateBattle(resolved, set, CTProvider, CTEncounter, CTScript, session));
  TEST_CHECK(session->ParticipantCount() == 64u);
  const auto participants = session->Participants();
  ContentID guard;
  TEST_OK(ParseID("battle.ct:battle.action/guard", guard));
  for (const auto& participant : participants)
    TEST_OK(session->SubmitAction(participant.handle, guard, participant.handle));
  const auto after = session->Participants();
  std::size_t pending = 0;
  for (const auto& participant : after)
    if (participant.actionPending)
      ++pending;
  TEST_CHECK(pending == 64u);
  TEST_CHECK(session->ParticipantCount() == 64u);
  return true;
}

bool TestPresentationProviderInvariance()
{
  CT::ContentIO::AuthoredContentSet battleSet;
  std::shared_ptr<const ResolvedContent> battleResolved;
  TEST_OK(LoadContent(std::filesystem::path(CTRoot), CTCampaign, battleResolved, battleSet));

  // Existing accepted presentation slice with a deterministic headless provider.
  CT::ContentIO::AuthoredContentSet showSet;
  std::shared_ptr<const ResolvedContent> showResolved;
  TEST_OK(LoadContent(std::filesystem::path(PresentationRoot), "presentation.slice:campaign.definition/night_show",
                      showResolved, showSet));
  CT::Presentation::ProviderDeclaration declaration;
  declaration.name = "m8_headless";
  for (const auto& descriptor : CT::Presentation::BuiltinCapabilities())
    declaration.capabilities.push_back(
      CT::Presentation::ProviderCapability{descriptor.token, descriptor.token == "modern.high_resolution" ? 2u : 1u});
  declaration.capabilities.push_back(CT::Presentation::ProviderCapability{"studio.parallax_boost", 1});
  CT::Presentation::HeadlessRecordingProvider provider(declaration, 1024);
  CampaignOptions showOptions;
  showOptions.scriptSources = showSet.scriptSources;
  ContentID presenter;
  TEST_OK(ParseID("presentation.slice:script.definition/presenter", presenter));
  showOptions.scriptGrants.push_back(CapabilityGrant{presenter, {"presentation.emit", "time.read"}});
  showOptions.presentationProvider = &provider;
  showOptions.presentationLocale = "en";
  ContentID showCampaign;
  TEST_OK(ParseID("presentation.slice:campaign.definition/night_show", showCampaign));
  std::unique_ptr<CampaignSession> show;
  TEST_OK(CampaignSession::Create(showResolved, showCampaign, 42, show, showOptions));
  TEST_CHECK(show->PresentationSession() != nullptr);

  std::unique_ptr<BattleSession> withoutPresentation;
  std::unique_ptr<BattleSession> withPresentation;
  TEST_OK(CreateBattle(battleResolved, battleSet, CTProvider, CTEncounter, CTScript, withoutPresentation));
  TEST_OK(CreateBattle(battleResolved, battleSet, CTProvider, CTEncounter, CTScript, withPresentation));
  TEST_CHECK(DriveManual(*withoutPresentation, 100));
  // Drive the second battle while mapping and evaluating every semantic observation.
  for (std::size_t step = 0; step < 100 && withPresentation->Lifecycle() == BattleLifecycle::Active; ++step)
  {
    const auto participants = withPresentation->Participants();
    for (const auto& participant : participants)
    {
      if (!participant.alive || participant.controller != CT::Content::BattleController::Manual ||
          participant.actionPending)
        continue;
      for (const auto& action : participant.actions)
        if (withPresentation->SubmitAction(participant.handle, action))
          break;
    }
    const std::size_t observationBefore = withPresentation->Observations().size();
    TEST_OK(withPresentation->AdvanceTick());
    const auto& observations = withPresentation->Observations();
    for (std::size_t index = observationBefore; index < observations.size(); ++index)
    {
      CT::Presentation::PresentationFrame frame;
      TEST_OK(show->EvaluateBattlePresentation(observations[index], withPresentation->Tick(), "camp", &frame));
      TEST_CHECK(!frame.displayList.empty());
    }
  }
  TEST_CHECK(withPresentation->Lifecycle() == BattleLifecycle::Completed);
  TEST_CHECK(withoutPresentation->SemanticText() == withPresentation->SemanticText());
  TEST_CHECK(withoutPresentation->SemanticFingerprint() == withPresentation->SemanticFingerprint());
  TEST_CHECK(withoutPresentation->Outcome() == withPresentation->Outcome());
  const auto mapped =
    CT::Campaign::MapBattlePresentationObservation(withPresentation->Observations().front(), 3, "camp");
  TEST_CHECK(mapped.logicalTick == 3u);
  TEST_CHECK(mapped.sceneKey == "camp");
  TEST_CHECK(mapped.entities.size() == 1u);
  TEST_CHECK(mapped.signals.size() == 1u);
  TEST_CHECK(provider.Frames().size() > 0u);
  return true;
}

} // namespace

int main()
{
  if (!TestCTProfileLifecycleOwnershipAndActions())
    return 1;
  if (!TestTraceInvarianceAndRNGIsolation())
    return 1;
  if (!TestCivicProfileMateriallyDifferent())
    return 1;
  if (!TestFailuresSecurityAndResourceBudgets())
    return 1;
  if (!TestCampaignOutcomeDuplicateAndHandover())
    return 1;
  if (!TestContentReplacementAndAuthoredChangesWithoutRebuild())
    return 1;
  if (!TestDynamicCapacityGrowth())
    return 1;
  if (!TestPresentationProviderInvariance())
    return 1;
  std::cout << "m8-battle: all checks passed\n";
  return 0;
}
