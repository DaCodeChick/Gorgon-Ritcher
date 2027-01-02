#include "../../tests/test_file_support.hpp"

#include <ct/battle/battle_session.hpp>
#include <ct/content/battle_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content_io/authored_content.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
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

using CT::Battle::BattleLifecycle;
using CT::Battle::BattleOptions;
using CT::Battle::BattleSession;
using CT::Content::ContentID;
using CT::Content::ResolvedContent;
using CT::Core::Status;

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

BattleOptions MakeOptions(const CT::ContentIO::AuthoredContentSet& set, std::string_view scriptText, bool trace)
{
  BattleOptions options;
  options.seed = 7;
  options.enableTrace = trace;
  options.maxTraceEvents = 1024;
  options.scriptSources = set.scriptSources;
  ContentID script;
  (void)ParseID(scriptText, script);
  options.scriptGrants.push_back(CT::Scripting::CapabilityGrant{script, {"rules.hook"}});
  return options;
}

Status Create(const std::shared_ptr<const ResolvedContent>& resolved, const CT::ContentIO::AuthoredContentSet& set,
              std::string_view providerText, std::string_view encounterText, std::string_view scriptText,
              BattleOptions options, std::unique_ptr<BattleSession>& out)
{
  (void)set;
  (void)scriptText;
  ContentID provider;
  ContentID encounter;
  Status status = ParseID(providerText, provider);
  if (!status)
    return status;
  status = ParseID(encounterText, encounter);
  if (!status)
    return status;
  return BattleSession::Create(resolved, provider, encounter, std::move(options), out);
}

bool Drive(BattleSession& session, std::size_t maxTicks)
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

bool Report(const Status& status, std::string_view context)
{
  if (status)
    return true;
  const auto& diagnostic = status.Diagnostics().front();
  std::cerr << context << ": " << CT::Core::ToString(diagnostic.category) << '/' << diagnostic.code << ": "
            << diagnostic.message << '\n';
  return false;
}

bool MeasureProfile(const char* name, const std::filesystem::path& root, std::string_view campaign,
                    std::string_view provider, std::string_view encounter, std::string_view script)
{
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!Report(LoadContent(root, campaign, resolved, set), "load"))
    return false;
  std::unique_ptr<BattleSession> plain;
  std::unique_ptr<BattleSession> traced;
  if (!Report(Create(resolved, set, provider, encounter, script, MakeOptions(set, script, false), plain), "create"))
    return false;
  if (!Report(Create(resolved, set, provider, encounter, script, MakeOptions(set, script, true), traced), "create"))
    return false;
  if (!Drive(*plain, 200) || !Drive(*traced, 200))
  {
    std::cerr << "profile did not complete\n";
    return false;
  }
  const auto stats = plain->HookStats();
  const std::size_t semanticBytes = plain->SemanticText().size();
  const std::size_t traceEvents = traced->Simulation().Trace().size();
  const std::size_t traceBytes = traced->Simulation().TraceText().size();
  const bool invariant = plain->SemanticFingerprint() == traced->SemanticFingerprint() &&
                         plain->Outcome() == traced->Outcome() && plain->Simulation().Trace().empty();
  std::cout << "budget profile=" << name << " participants=" << plain->ParticipantCount() << " ticks=" << plain->Tick()
            << " actions_resolved="
            << static_cast<std::size_t>(std::count_if(plain->Observations().begin(), plain->Observations().end(),
                                                      [](const auto& value)
                                                      { return value.kind == "battle.action_resolved"; }))
            << " hook_invocations=" << stats.invocations << " host_calls=0 safepoints=" << stats.safepointsTotal
            << " vm_bytes=" << stats.vmMemoryBytes << " vm_peak_bytes=" << stats.vmPeakMemoryBytes
            << " compiled_bytes=" << stats.compiledBytes << " observations=" << plain->Observations().size()
            << " semantic_bytes=" << semanticBytes << " untraced_events=0 traced_events=" << traceEvents
            << " traced_bytes=" << traceBytes << " trace_invariance=" << (invariant ? 1 : 0)
            << " rng_streams=" << plain->Simulation().RNG().StreamCount() << " fingerprint=" << std::hex
            << std::uppercase << plain->SemanticFingerprint() << std::dec << '\n';
  return invariant;
}

bool MeasureCapacity()
{
  TemporaryDirectory temp("ct_m8_budget", "capacity");
  CopyTree(std::filesystem::path(CT_M8_CT_ROOT), temp.path);
  std::filesystem::path pkgPath = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = ReadText(pkgPath);
  const std::string originalEncounter = R"(    participant hero battle.ct:battle.character/hero party manual 0 0
    participant healer battle.ct:battle.character/healer party manual 1 0
    participant imp1 battle.ct:battle.character/imp hostiles enemy 3 0
    participant imp2 battle.ct:battle.character/imp hostiles enemy 4 1)";
  std::string generated = "    participant hero battle.ct:battle.character/hero party manual 0 0\n";
  generated += "    participant healer battle.ct:battle.character/healer party manual 1 0\n";
  for (int index = 0; index < 62; ++index)
  {
    generated += "    participant extra" + std::to_string(index) + " battle.ct:battle.character/imp party manual " +
                 std::to_string(index % 16) + " " + std::to_string(index / 16) + "\n";
  }
  generated.pop_back();
  pkg = ReplaceOnce(pkg, originalEncounter, generated);
  pkg = ReplaceOnce(pkg, "party_max_active 3", "party_max_active 64");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                    "    action battle.ct:battle.action/lunge");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/mend",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                    "    action battle.ct:battle.action/mend");
  pkg = ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    slot weapon\n    tag hostile",
                    "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                    "    slot weapon\n    tag hostile");
  if (pkg.empty())
  {
    std::cerr << "capacity fixture replacement failed\n";
    return false;
  }
  WriteText(pkgPath, pkg);
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!Report(LoadContent(temp.path, "battle.ct:campaign.definition/skirmish", resolved, set), "capacity load"))
    return false;
  std::unique_ptr<BattleSession> session;
  if (!Report(Create(resolved, set, "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                     "battle.ct:script.definition/rules", MakeOptions(set, "battle.ct:script.definition/rules", false),
                     session),
              "capacity create"))
    return false;
  const auto participants = session->Participants();
  ContentID guard;
  if (!Report(ParseID("battle.ct:battle.action/guard", guard), "capacity id"))
    return false;
  std::size_t pending = 0;
  for (const auto& participant : participants)
    if (session->SubmitAction(participant.handle, guard, participant.handle))
      ++pending;
  const auto stats = session->HookStats();
  std::cout << "budget capacity participants=" << session->ParticipantCount() << " pending=" << pending
            << " hook_invocations=" << stats.invocations << " safepoints=" << stats.safepointsTotal
            << " vm_bytes=" << stats.vmMemoryBytes << " vm_peak_bytes=" << stats.vmPeakMemoryBytes
            << " encounter_participants=" << session->Profile().encounters[0].participants.size() << '\n';
  return session->ParticipantCount() == 64u && pending == 64u;
}

bool MeasureStatusGrowth()
{
  TemporaryDirectory temp("ct_m8_budget", "status");
  CopyTree(std::filesystem::path(CT_M8_CT_ROOT), temp.path);
  std::filesystem::path pkgPath = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = ReadText(pkgPath);
  pkg = ReplaceOnce(pkg, "    participant healer battle.ct:battle.character/healer party manual 1 0\n", "");
  pkg = ReplaceOnce(pkg, "    participant imp2 battle.ct:battle.character/imp hostiles enemy 4 1\n", "");
  pkg = ReplaceOnce(pkg, "scheduling atb", "scheduling atb");
  pkg = ReplaceOnce(pkg, "ready_threshold 100", "ready_threshold 1");
  pkg = ReplaceOnce(pkg, "    attribute battle.ct:battle.attribute/hp 40",
                    "    attribute battle.ct:battle.attribute/hp 9999");
  pkg = ReplaceOnce(
    pkg, "    attribute battle.ct:battle.attribute/attack 8\n    attribute battle.ct:battle.attribute/defense 1",
    "    attribute battle.ct:battle.attribute/attack 1\n    attribute battle.ct:battle.attribute/defense 1");
  std::string definitions;
  std::string loadout;
  for (int index = 0; index < 16; ++index)
  {
    const std::string suffix = std::to_string(index);
    definitions += "  status battle.ct:battle.status/s" + suffix + "\n    label \"Synthetic " + suffix +
                   "\"\n    duration 64\n    stacking refresh\n    prevents false\n  end\n";
    definitions +=
      "  action battle.ct:battle.action/a" + suffix + "\n    label \"Synthetic action " + suffix +
      "\"\n    target self\n    cost battle.ct:battle.attribute/mp 1\n    status battle.ct:battle.status/s" + suffix +
      " 64\n    move 0 0\n  end\n";
    loadout += "    action battle.ct:battle.action/a" + suffix + "\n";
  }
  pkg = ReplaceOnce(pkg, "  action battle.ct:battle.action/strike",
                    definitions + "  action battle.ct:battle.action/strike");
  pkg =
    ReplaceOnce(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                "    action battle.ct:battle.action/strike\n" + loadout + "    action battle.ct:battle.action/lunge");
  if (pkg.empty())
  {
    std::cerr << "status growth fixture replacement failed\n";
    return false;
  }
  WriteText(pkgPath, pkg);
  CT::ContentIO::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!Report(LoadContent(temp.path, "battle.ct:campaign.definition/skirmish", resolved, set), "status load"))
    return false;
  std::unique_ptr<BattleSession> session;
  if (!Report(Create(resolved, set, "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                     "battle.ct:script.definition/rules", MakeOptions(set, "battle.ct:script.definition/rules", false),
                     session),
              "status create"))
    return false;
  const auto participants = session->Participants();
  CT::Sim::EntityID hero{};
  for (const auto& participant : participants)
    if (participant.slot == "hero")
      hero = participant.handle;
  std::size_t maxStatuses = 0;
  std::size_t changedEvents = 0;
  std::size_t nextAction = 0;
  for (int step = 0; step < 96 && (nextAction < 16 || session->Participant(hero)->actionPending); ++step)
  {
    const auto before = session->Participant(hero);
    if (!before.has_value())
      return false;
    if (!before->actionPending)
    {
      ContentID action;
      const std::string text = "battle.ct:battle.action/a" + std::to_string(nextAction);
      if (!Report(ParseID(text, action), "status action id"))
        return false;
      if (!Report(session->SubmitAction(hero, action, hero), "status submit"))
        return false;
      ++nextAction;
    }
    if (!Report(session->AdvanceTick(), "status tick"))
      return false;
    const auto view = session->Participant(hero);
    if (view.has_value())
      maxStatuses = std::max(maxStatuses, view->statuses.size());
  }
  for (const auto& observation : session->Observations())
    if (observation.kind == "battle.status_changed")
      ++changedEvents;
  const auto stats = session->HookStats();
  std::cout << "budget status_growth participants=" << session->ParticipantCount() << " active_statuses=" << maxStatuses
            << " status_changed_events=" << changedEvents
            << " status_limit=" << CT::Battle::BattleLimits{}.maxStatusesPerParticipant
            << " hook_invocations=" << stats.invocations << " safepoints=" << stats.safepointsTotal << '\n';
  return maxStatuses == 16u && changedEvents >= 16u;
}

} // namespace

int main()
{
  if (!MeasureProfile("ct", std::filesystem::path(CT_M8_CT_ROOT), "battle.ct:campaign.definition/skirmish",
                      "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                      "battle.ct:script.definition/rules"))
    return 1;
  if (!MeasureProfile("civic", std::filesystem::path(CT_M8_CIVIC_ROOT), "battle.civic:campaign.definition/council",
                      "battle.civic:battle.profile/civic_round", "battle.civic:battle.encounter/council",
                      "battle.civic:script.definition/rules"))
    return 1;
  if (!MeasureCapacity())
    return 1;
  if (!MeasureStatusGrowth())
    return 1;
  const CT::Battle::BattleLimits limits;
  std::cout << "budget limits participants=" << limits.maxParticipants
            << " statuses=" << limits.maxStatusesPerParticipant << " actions=" << limits.maxActionsPerParticipant
            << " attributes=" << limits.maxAttributesPerParticipant << " pending=" << limits.maxPendingActions
            << " ticks=" << limits.maxTicks << " hook_calls_per_tick=" << limits.maxHookCallsPerTick
            << " deltas_per_hook_output=" << limits.maxDeltasPerHookOutput
            << " rule_hook_calls=" << CT::Scripting::RuleHookLimits{}.maxHookCalls << '\n';
  std::cout << "m8-budget: all measurements completed\n";
  return 0;
}
