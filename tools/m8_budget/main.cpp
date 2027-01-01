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

namespace
{

using ct::battle::BattleLifecycle;
using ct::battle::BattleOptions;
using ct::battle::BattleSession;
using ct::content::ContentId;
using ct::content::ResolvedContent;
using ct::core::Status;

struct TemporaryDirectory final
{
  std::filesystem::path path{};

  explicit TemporaryDirectory(std::string_view name)
  {
    path = std::filesystem::temp_directory_path() / ("ct_m8_budget_" + std::string(name));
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

std::string read_text(const std::filesystem::path& path)
{
  std::ifstream stream(path, std::ios::binary);
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  return buffer.str();
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

void copy_tree(const std::filesystem::path& from, const std::filesystem::path& to)
{
  std::filesystem::copy(from, to,
                        std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
}

std::string replace_once(std::string text, std::string_view from, std::string_view to)
{
  const std::size_t position = text.find(from);
  if (position == std::string::npos)
    return {};
  text.replace(position, from.size(), to);
  return text;
}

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

BattleOptions make_options(const ct::content_io::AuthoredContentSet& set, std::string_view script_text, bool trace)
{
  BattleOptions options;
  options.seed = 7;
  options.enable_trace = trace;
  options.max_trace_events = 1024;
  options.script_sources = set.script_sources;
  ContentId script;
  (void)parse_id(script_text, script);
  options.script_grants.push_back(ct::scripting::CapabilityGrant{script, {"rules.hook"}});
  return options;
}

Status create(const std::shared_ptr<const ResolvedContent>& resolved, const ct::content_io::AuthoredContentSet& set,
              std::string_view provider_text, std::string_view encounter_text, std::string_view script_text,
              BattleOptions options, std::unique_ptr<BattleSession>& out)
{
  (void)set;
  (void)script_text;
  ContentId provider;
  ContentId encounter;
  Status status = parse_id(provider_text, provider);
  if (!status)
    return status;
  status = parse_id(encounter_text, encounter);
  if (!status)
    return status;
  return BattleSession::create(resolved, provider, encounter, std::move(options), out);
}

bool drive(BattleSession& session, std::size_t max_ticks)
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

bool report(const Status& status, std::string_view context)
{
  if (status)
    return true;
  const auto& diagnostic = status.diagnostics().front();
  std::cerr << context << ": " << ct::core::to_string(diagnostic.category) << '/' << diagnostic.code << ": "
            << diagnostic.message << '\n';
  return false;
}

bool measure_profile(const char* name, const std::filesystem::path& root, std::string_view campaign,
                     std::string_view provider, std::string_view encounter, std::string_view script)
{
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!report(load_content(root, campaign, resolved, set), "load"))
    return false;
  std::unique_ptr<BattleSession> plain;
  std::unique_ptr<BattleSession> traced;
  if (!report(create(resolved, set, provider, encounter, script, make_options(set, script, false), plain), "create"))
    return false;
  if (!report(create(resolved, set, provider, encounter, script, make_options(set, script, true), traced), "create"))
    return false;
  if (!drive(*plain, 200) || !drive(*traced, 200))
  {
    std::cerr << "profile did not complete\n";
    return false;
  }
  const auto stats = plain->hook_stats();
  const std::size_t semantic_bytes = plain->semantic_text().size();
  const std::size_t trace_events = traced->simulation().trace().size();
  const std::size_t trace_bytes = traced->simulation().trace_text().size();
  const bool invariant = plain->semantic_fingerprint() == traced->semantic_fingerprint() &&
                         plain->outcome() == traced->outcome() && plain->simulation().trace().empty();
  std::cout << "budget profile=" << name << " participants=" << plain->participant_count() << " ticks=" << plain->tick()
            << " actions_resolved="
            << static_cast<std::size_t>(std::count_if(plain->observations().begin(), plain->observations().end(),
                                                      [](const auto& value)
                                                      { return value.kind == "battle.action_resolved"; }))
            << " hook_invocations=" << stats.invocations << " host_calls=0 safepoints=" << stats.safepoints_total
            << " vm_bytes=" << stats.vm_memory_bytes << " vm_peak_bytes=" << stats.vm_peak_memory_bytes
            << " compiled_bytes=" << stats.compiled_bytes << " observations=" << plain->observations().size()
            << " semantic_bytes=" << semantic_bytes << " untraced_events=0 traced_events=" << trace_events
            << " traced_bytes=" << trace_bytes << " trace_invariance=" << (invariant ? 1 : 0)
            << " rng_streams=" << plain->simulation().rng().stream_count() << " fingerprint=" << std::hex
            << std::uppercase << plain->semantic_fingerprint() << std::dec << '\n';
  return invariant;
}

bool measure_capacity()
{
  TemporaryDirectory temp("capacity");
  copy_tree(std::filesystem::path(CT_M8_CT_ROOT), temp.path);
  std::filesystem::path pkg_path = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = read_text(pkg_path);
  const std::string original_encounter = R"(    participant hero battle.ct:battle.character/hero party manual 0 0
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
  pkg = replace_once(pkg, original_encounter, generated);
  pkg = replace_once(pkg, "party_max_active 3", "party_max_active 64");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                     "    action battle.ct:battle.action/lunge");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/mend",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                     "    action battle.ct:battle.action/mend");
  pkg = replace_once(pkg, "    action battle.ct:battle.action/strike\n    slot weapon\n    tag hostile",
                     "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/guard\n"
                     "    slot weapon\n    tag hostile");
  if (pkg.empty())
  {
    std::cerr << "capacity fixture replacement failed\n";
    return false;
  }
  write_text(pkg_path, pkg);
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!report(load_content(temp.path, "battle.ct:campaign.definition/skirmish", resolved, set), "capacity load"))
    return false;
  std::unique_ptr<BattleSession> session;
  if (!report(create(resolved, set, "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                     "battle.ct:script.definition/rules", make_options(set, "battle.ct:script.definition/rules", false),
                     session),
              "capacity create"))
    return false;
  const auto participants = session->participants();
  ContentId guard;
  if (!report(parse_id("battle.ct:battle.action/guard", guard), "capacity id"))
    return false;
  std::size_t pending = 0;
  for (const auto& participant : participants)
    if (session->submit_action(participant.handle, guard, participant.handle))
      ++pending;
  const auto stats = session->hook_stats();
  std::cout << "budget capacity participants=" << session->participant_count() << " pending=" << pending
            << " hook_invocations=" << stats.invocations << " safepoints=" << stats.safepoints_total
            << " vm_bytes=" << stats.vm_memory_bytes << " vm_peak_bytes=" << stats.vm_peak_memory_bytes
            << " encounter_participants=" << session->profile().encounters[0].participants.size() << '\n';
  return session->participant_count() == 64u && pending == 64u;
}

bool measure_status_growth()
{
  TemporaryDirectory temp("status");
  copy_tree(std::filesystem::path(CT_M8_CT_ROOT), temp.path);
  std::filesystem::path pkg_path = temp.path / "battle_ct_slice.ctpkg";
  std::string pkg = read_text(pkg_path);
  pkg = replace_once(pkg, "    participant healer battle.ct:battle.character/healer party manual 1 0\n", "");
  pkg = replace_once(pkg, "    participant imp2 battle.ct:battle.character/imp hostiles enemy 4 1\n", "");
  pkg = replace_once(pkg, "scheduling atb", "scheduling atb");
  pkg = replace_once(pkg, "ready_threshold 100", "ready_threshold 1");
  pkg = replace_once(pkg, "    attribute battle.ct:battle.attribute/hp 40",
                     "    attribute battle.ct:battle.attribute/hp 9999");
  pkg = replace_once(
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
  pkg = replace_once(pkg, "  action battle.ct:battle.action/strike",
                     definitions + "  action battle.ct:battle.action/strike");
  pkg =
    replace_once(pkg, "    action battle.ct:battle.action/strike\n    action battle.ct:battle.action/lunge",
                 "    action battle.ct:battle.action/strike\n" + loadout + "    action battle.ct:battle.action/lunge");
  if (pkg.empty())
  {
    std::cerr << "status growth fixture replacement failed\n";
    return false;
  }
  write_text(pkg_path, pkg);
  ct::content_io::AuthoredContentSet set;
  std::shared_ptr<const ResolvedContent> resolved;
  if (!report(load_content(temp.path, "battle.ct:campaign.definition/skirmish", resolved, set), "status load"))
    return false;
  std::unique_ptr<BattleSession> session;
  if (!report(create(resolved, set, "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                     "battle.ct:script.definition/rules", make_options(set, "battle.ct:script.definition/rules", false),
                     session),
              "status create"))
    return false;
  const auto participants = session->participants();
  ct::sim::EntityId hero{};
  for (const auto& participant : participants)
    if (participant.slot == "hero")
      hero = participant.handle;
  std::size_t max_statuses = 0;
  std::size_t changed_events = 0;
  std::size_t next_action = 0;
  for (int step = 0; step < 96 && (next_action < 16 || session->participant(hero)->action_pending); ++step)
  {
    const auto before = session->participant(hero);
    if (!before.has_value())
      return false;
    if (!before->action_pending)
    {
      ContentId action;
      const std::string text = "battle.ct:battle.action/a" + std::to_string(next_action);
      if (!report(parse_id(text, action), "status action id"))
        return false;
      if (!report(session->submit_action(hero, action, hero), "status submit"))
        return false;
      ++next_action;
    }
    if (!report(session->advance_tick(), "status tick"))
      return false;
    const auto view = session->participant(hero);
    if (view.has_value())
      max_statuses = std::max(max_statuses, view->statuses.size());
  }
  for (const auto& observation : session->observations())
    if (observation.kind == "battle.status_changed")
      ++changed_events;
  const auto stats = session->hook_stats();
  std::cout << "budget status_growth participants=" << session->participant_count()
            << " active_statuses=" << max_statuses << " status_changed_events=" << changed_events
            << " status_limit=" << ct::battle::BattleLimits{}.max_statuses_per_participant
            << " hook_invocations=" << stats.invocations << " safepoints=" << stats.safepoints_total << '\n';
  return max_statuses == 16u && changed_events >= 16u;
}

} // namespace

int main()
{
  if (!measure_profile("ct", std::filesystem::path(CT_M8_CT_ROOT), "battle.ct:campaign.definition/skirmish",
                       "battle.ct:battle.profile/ct_compat", "battle.ct:battle.encounter/skirmish",
                       "battle.ct:script.definition/rules"))
    return 1;
  if (!measure_profile("civic", std::filesystem::path(CT_M8_CIVIC_ROOT), "battle.civic:campaign.definition/council",
                       "battle.civic:battle.profile/civic_round", "battle.civic:battle.encounter/council",
                       "battle.civic:script.definition/rules"))
    return 1;
  if (!measure_capacity())
    return 1;
  if (!measure_status_growth())
    return 1;
  const ct::battle::BattleLimits limits;
  std::cout << "budget limits participants=" << limits.max_participants
            << " statuses=" << limits.max_statuses_per_participant << " actions=" << limits.max_actions_per_participant
            << " attributes=" << limits.max_attributes_per_participant << " pending=" << limits.max_pending_actions
            << " ticks=" << limits.max_ticks << " hook_calls_per_tick=" << limits.max_hook_calls_per_tick
            << " deltas_per_hook_output=" << limits.max_deltas_per_hook_output
            << " rule_hook_calls=" << ct::scripting::RuleHookLimits{}.max_hook_calls << '\n';
  std::cout << "m8-budget: all measurements completed\n";
  return 0;
}
