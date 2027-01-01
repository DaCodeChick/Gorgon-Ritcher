#include "../simulation/entity_store_access.hpp"

#include <ct/battle/battle_session.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/fixed_width.hpp>
#include <ct/core/hash.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::battle
{
namespace
{
core::Status validation_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

core::Status refused_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::refused, std::move(code), std::move(message));
}

core::Status resource_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, std::move(code), std::move(message));
}

std::string local_token(const content::ContentId& id)
{
  return id.local_name().value();
}

std::string hex_u64(std::uint64_t value)
{
  constexpr char digits[] = "0123456789abcdef";
  std::string out(16, '0');
  for (std::size_t index = 0; index < 16; ++index)
    out[15 - index] = digits[(value >> (index * 4u)) & 0x0Fu];
  return out;
}

using scripting::RuleHookInput;
using scripting::RuleHookValue;
using scripting::RuleHookValueKind;

struct ParticipantTag final
{
  std::size_t index{0};
  std::string slot{};
  content::ContentId character{};
  std::string team{};
  content::BattleController controller{content::BattleController::manual};
  bool alive{true};
};

struct PositionComponent final
{
  std::int64_t x{0};
  std::int64_t y{0};
};

struct AttributeBag final
{
  struct Entry final
  {
    content::ContentId id{};
    std::int64_t base{0};
  };
  std::vector<Entry> entries{};
};

struct StatusBag final
{
  struct Entry final
  {
    content::ContentId id{};
    std::int64_t remaining{0};
  };
  std::vector<Entry> entries{};
};

struct EquipmentBag final
{
  std::vector<content::ContentId> equipped{};
};

struct LoadoutComponent final
{
  std::vector<content::ContentId> actions{};
};

struct ReadinessComponent final
{
  std::int64_t readiness{0};
  bool acted{false};
};

struct PendingActionComponent final
{
  bool pending{false};
  content::ContentId action{};
  std::optional<std::size_t> target{};
};

struct BattleStateComponent final
{
  std::int64_t round{0};
  bool round_open{false};
  bool failed{false};
  bool completed{false};
};

using ComponentRegistry = sim::detail::EntityStoreAccess;
} // namespace

const char* to_string(BattleLifecycle value) noexcept
{
  switch (value)
  {
    case BattleLifecycle::active:
      return "active";
    case BattleLifecycle::completed:
      return "completed";
    case BattleLifecycle::failed:
      return "failed";
  }
  return "active";
}

/// @cond INTERNAL
struct BattleSession::Impl final
{
  std::shared_ptr<const content::ResolvedContent> resolved{};
  content::BattleProfileDefinition profile{};
  content::BattleEncounterDefinition encounter{};
  content::ContentId provider_id{};
  content::ContentId encounter_id{};
  BattleOptions options{};
  sim::Simulation simulation{};
  std::unique_ptr<scripting::RuleRuntime> rules{};
  std::vector<sim::EntityId> entity_order{};
  sim::EntityId controller_handle{};
  std::vector<BattleObservation> observations{};
  std::optional<BattleOutcome> outcome{};
  BattleLifecycle lifecycle{BattleLifecycle::active};
  std::uint64_t rng_draws{0};
  std::size_t hook_calls_this_tick{0};
  std::size_t active_pending_actions{0};

  // Lookup helpers over immutable profile content.
  const content::BattleAttributeDefinition* find_attribute(const content::ContentId& id) const noexcept
  {
    for (const auto& attribute : profile.attributes)
      if (attribute.id == id)
        return &attribute;
    return nullptr;
  }
  const content::BattleStatusDefinition* find_status(const content::ContentId& id) const noexcept
  {
    for (const auto& status : profile.statuses)
      if (status.id == id)
        return &status;
    return nullptr;
  }
  const content::BattleActionDefinition* find_action(const content::ContentId& id) const noexcept
  {
    for (const auto& action : profile.actions)
      if (action.id == id)
        return &action;
    return nullptr;
  }
  const content::BattleEquipmentDefinition* find_equipment(const content::ContentId& id) const noexcept
  {
    for (const auto& equipment : profile.equipment)
      if (equipment.id == id)
        return &equipment;
    return nullptr;
  }
  const content::BattleCharacterDefinition* find_character(const content::ContentId& id) const noexcept
  {
    for (const auto& character : profile.characters)
      if (character.id == id)
        return &character;
    return nullptr;
  }
  std::string hook_function(std::string_view hook) const
  {
    for (const auto& binding : profile.hooks)
      if (binding.hook == hook)
        return binding.function;
    return {};
  }

  bool tracing() const noexcept { return simulation.trace_options().enabled; }
  void trace(sim::TraceEventKind kind, std::string_view label, std::int64_t value = 0)
  {
    if (!tracing())
      return;
    simulation.record_trace_event(kind, label, value);
  }
  void observe(std::string kind, std::string subject, std::string key, std::int64_t value)
  {
    observations.push_back(BattleObservation{std::move(kind), std::move(subject), std::move(key), value});
  }
  void trace_event(std::string label, std::int64_t value = 0)
  {
    if (!tracing())
      return;
    simulation.record_trace_event(sim::TraceEventKind::observation, label, value);
  }

  entt::registry& registry() noexcept
  {
    return ComponentRegistry::registry(sim::detail::SimulationAccess::entities(simulation));
  }
  const entt::registry& registry() const noexcept
  {
    return ComponentRegistry::registry(
      sim::detail::SimulationAccess::entities(const_cast<sim::Simulation&>(simulation)));
  }

  core::Status resolve_participant(sim::EntityId handle, entt::entity& out) const
  {
    return ComponentRegistry::resolve(sim::detail::SimulationAccess::entities(const_cast<sim::Simulation&>(simulation)),
                                      handle, out);
  }

  std::vector<entt::entity> sorted_participants(entt::registry& reg) const
  {
    std::vector<entt::entity> entities;
    auto view = reg.view<ParticipantTag, PositionComponent, AttributeBag, StatusBag, EquipmentBag, LoadoutComponent,
                         ReadinessComponent, PendingActionComponent>();
    view.each([&](entt::entity entity, const ParticipantTag&, const PositionComponent&, const AttributeBag&,
                  const StatusBag&, const EquipmentBag&, const LoadoutComponent&, const ReadinessComponent&,
                  const PendingActionComponent&) { entities.push_back(entity); });
    std::sort(entities.begin(), entities.end(), [&](entt::entity first, entt::entity second)
              { return reg.get<ParticipantTag>(first).index < reg.get<ParticipantTag>(second).index; });
    return entities;
  }

  const content::BattleAttributeDefinition& attribute_definition(std::size_t index) const noexcept
  {
    return profile.attributes[index];
  }
  const AttributeBag::Entry* attribute_entry(const AttributeBag& bag, const content::ContentId& id) const noexcept
  {
    for (const auto& entry : bag.entries)
      if (entry.id == id)
        return &entry;
    return nullptr;
  }
  AttributeBag::Entry* attribute_entry(AttributeBag& bag, const content::ContentId& id) const noexcept
  {
    for (auto& entry : bag.entries)
      if (entry.id == id)
        return &entry;
    return nullptr;
  }

  core::Status invoke_hook(std::string_view hook, const RuleHookInput& input, RuleHookValue& output)
  {
    if (hook_calls_this_tick >= options.limits.max_hook_calls_per_tick)
    {
      trace(sim::TraceEventKind::budget_exhausted, "battle.hook_tick_limit", 0);
      return resource_error("battle.hook_call_limit_exceeded", "Rule-hook calls per tick exceed the configured limit");
    }
    ++hook_calls_this_tick;
    const std::string function = hook_function(hook);
    if (function.empty())
      return validation_error("battle.hook_missing", "Provider does not bind hook '" + std::string(hook) + "'");
    const core::Status status = rules->invoke(function, input, output);
    if (!status)
      return status;
    return core::Status::ok();
  }

  core::Status attribute_final_delta(entt::registry& reg, entt::entity entity, const content::ContentId& attribute_id,
                                     std::int64_t base_value, std::int64_t& delta_out)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::from_integer(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::from_string(tag.team)});
    input.push_back({"attribute", RuleHookValue::from_string(attribute_id.canonical())});
    input.push_back({"base", RuleHookValue::from_integer(base_value)});
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    for (std::size_t index = 0; index < bag.entries.size(); ++index)
    {
      const auto& entry = bag.entries[index];
      const auto& attribute = profile.attributes[index];
      std::int64_t equipment_bonus = 0;
      for (const content::ContentId& equipped : reg.get<EquipmentBag>(entity).equipped)
      {
        const auto* equipment = find_equipment(equipped);
        if (equipment == nullptr)
          continue;
        for (const auto& bonus : equipment->bonuses)
          if (bonus.attribute == entry.id)
          {
            std::int64_t sum = 0;
            if (!core::checked_add_i64(equipment_bonus, bonus.amount, sum))
              return validation_error("battle.arithmetic_overflow", "Equipment bonus sum overflows");
            equipment_bonus = sum;
          }
      }
      std::int64_t status_bonus = 0;
      for (const auto& active : reg.get<StatusBag>(entity).entries)
      {
        const auto* status_def = find_status(active.id);
        if (status_def == nullptr)
          continue;
        for (const auto& modifier : status_def->modifiers)
          if (modifier.attribute == entry.id)
          {
            std::int64_t sum = 0;
            if (!core::checked_add_i64(status_bonus, modifier.amount, sum))
              return validation_error("battle.arithmetic_overflow", "Status modifier sum overflows");
            status_bonus = sum;
          }
      }
      std::int64_t effective = 0;
      if (!core::checked_add_i64(entry.base, equipment_bonus, effective) ||
          !core::checked_add_i64(effective, status_bonus, effective))
        return validation_error("battle.arithmetic_overflow", "Effective attribute overflows");
      (void)attribute;
      input.push_back({"a_" + local_token(entry.id), RuleHookValue::from_integer(effective)});
      input.push_back({"i_" + local_token(entry.id), RuleHookValue::from_integer(static_cast<std::int64_t>(index))});
    }
    RuleHookValue result;
    if (core::Status status = invoke_hook("attribute_final", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::integer)
      return validation_error("battle.invalid_hook_output", "attribute_final must return an integer");
    delta_out = result.integer;
    return core::Status::ok();
  }

  core::Status effective_value(entt::registry& reg, entt::entity entity, std::size_t index, std::int64_t& out)
  {
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    if (index >= bag.entries.size())
      return validation_error("battle.invalid_attribute", "Attribute index is out of range");
    const auto& entry = bag.entries[index];
    std::int64_t equipment_bonus = 0;
    for (const content::ContentId& equipped : reg.get<EquipmentBag>(entity).equipped)
    {
      const auto* equipment = find_equipment(equipped);
      if (equipment == nullptr)
        continue;
      for (const auto& bonus : equipment->bonuses)
        if (bonus.attribute == entry.id)
        {
          std::int64_t sum = 0;
          if (!core::checked_add_i64(equipment_bonus, bonus.amount, sum))
            return validation_error("battle.arithmetic_overflow", "Equipment bonus overflows");
          equipment_bonus = sum;
        }
    }
    std::int64_t status_bonus = 0;
    for (const auto& active : reg.get<StatusBag>(entity).entries)
    {
      const auto* status_def = find_status(active.id);
      if (status_def == nullptr)
        continue;
      for (const auto& modifier : status_def->modifiers)
        if (modifier.attribute == entry.id)
        {
          std::int64_t sum = 0;
          if (!core::checked_add_i64(status_bonus, modifier.amount, sum))
            return validation_error("battle.arithmetic_overflow", "Status modifier overflows");
          status_bonus = sum;
        }
    }
    std::int64_t value = 0;
    if (!core::checked_add_i64(entry.base, equipment_bonus, value) ||
        !core::checked_add_i64(value, status_bonus, value))
      return validation_error("battle.arithmetic_overflow", "Effective attribute overflows");
    const auto& attribute = profile.attributes[index];
    std::int64_t delta = 0;
    if (core::Status status = attribute_final_delta(reg, entity, entry.id, value, delta); !status)
      return status;
    if (!core::checked_add_i64(value, delta, value))
      return validation_error("battle.arithmetic_overflow", "Final attribute value overflows");
    value = std::clamp(value, attribute.minimum, attribute.maximum);
    out = value;
    return core::Status::ok();
  }

  void add_attribute_fields(RuleHookInput& input, entt::registry& reg, entt::entity entity,
                            std::string_view value_prefix, std::string_view index_prefix, core::Status& status)
  {
    if (!status)
      return;
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    for (std::size_t index = 0; index < bag.entries.size(); ++index)
    {
      std::int64_t value = 0;
      status = effective_value(reg, entity, index, value);
      if (!status)
        return;
      const std::string token = local_token(bag.entries[index].id);
      input.push_back({std::string(value_prefix) + token, RuleHookValue::from_integer(value)});
      input.push_back(
        {std::string(index_prefix) + token, RuleHookValue::from_integer(static_cast<std::int64_t>(index))});
    }
  }

  core::Status apply_attribute_delta(entt::registry& reg, entt::entity entity, std::size_t index, std::int64_t delta)
  {
    AttributeBag& bag = reg.get<AttributeBag>(entity);
    if (index >= bag.entries.size())
      return validation_error("battle.invalid_hook_output", "Hook attribute delta index is out of range");
    const auto& definition = profile.attributes[index];
    std::int64_t sum = 0;
    if (!core::checked_add_i64(bag.entries[index].base, delta, sum))
      return validation_error("battle.arithmetic_overflow", "Attribute adjustment overflows signed 64-bit range");
    bag.entries[index].base = std::clamp(sum, definition.minimum, definition.maximum);
    observe("battle.resource_changed", reg.get<ParticipantTag>(entity).slot, definition.id.canonical(), delta);
    return core::Status::ok();
  }

  core::Status apply_flat_deltas(entt::registry& reg, entt::entity entity, const std::vector<std::int64_t>& flat,
                                 std::size_t max_pairs)
  {
    if (flat.size() % 2u != 0 || flat.size() / 2u > max_pairs)
      return validation_error("battle.invalid_hook_output",
                              "Hook delta output must be flat [attribute-index, delta] pairs within the limit");
    for (std::size_t offset = 0; offset < flat.size(); offset += 2u)
    {
      const std::int64_t index = flat[offset];
      if (index < 0 || static_cast<std::size_t>(index) >= profile.attributes.size())
        return validation_error("battle.invalid_hook_output", "Hook attribute index is out of range");
      if (core::Status status = apply_attribute_delta(reg, entity, static_cast<std::size_t>(index), flat[offset + 1u]);
          !status)
        return status;
    }
    return core::Status::ok();
  }

  core::Status validate_flat_deltas(const std::vector<std::int64_t>& flat, std::size_t max_pairs) const
  {
    if (flat.size() % 2u != 0 || flat.size() / 2u > max_pairs)
      return validation_error("battle.invalid_hook_output",
                              "Hook delta output must be flat [attribute-index, delta] pairs within the limit");
    for (std::size_t offset = 0; offset < flat.size(); offset += 2u)
      if (flat[offset] < 0 || static_cast<std::size_t>(flat[offset]) >= profile.attributes.size())
        return validation_error("battle.invalid_hook_output", "Hook attribute index is out of range");
    return core::Status::ok();
  }

  core::Status check_cost(entt::registry& reg, entt::entity actor, const content::BattleActionDefinition& action)
  {
    for (const auto& cost : action.costs)
    {
      std::size_t index = 0;
      bool found = false;
      const AttributeBag& bag = reg.get<AttributeBag>(actor);
      for (std::size_t i = 0; i < bag.entries.size(); ++i)
        if (bag.entries[i].id == cost.attribute)
        {
          index = i;
          found = true;
          break;
        }
      if (!found)
        return validation_error("battle.invalid_content", "Action cost references a missing attribute");
      std::int64_t value = 0;
      if (core::Status status = effective_value(reg, actor, index, value); !status)
        return status;
      if (value < cost.amount)
        return validation_error("battle.insufficient_resource",
                                "Actor '" + reg.get<ParticipantTag>(actor).slot + "' lacks resource for cost");
    }
    return core::Status::ok();
  }

  bool has_status(const entt::registry& reg, entt::entity entity, std::string_view status_token) const
  {
    for (const auto& active : reg.get<StatusBag>(entity).entries)
      if (local_token(active.id) == status_token)
        return true;
    return false;
  }

  bool prevented_by_status(const entt::registry& reg, entt::entity entity) const
  {
    for (const auto& active : reg.get<StatusBag>(entity).entries)
    {
      const auto* definition = find_status(active.id);
      if (definition != nullptr && definition->prevents_action)
        return true;
    }
    return false;
  }

  core::Status action_eligible_hook(entt::registry& reg, entt::entity actor, entt::entity target,
                                    const content::BattleActionDefinition& action)
  {
    const ParticipantTag& actor_tag = reg.get<ParticipantTag>(actor);
    const ParticipantTag& target_tag = reg.get<ParticipantTag>(target);
    RuleHookInput input;
    input.push_back({"actor", RuleHookValue::from_integer(static_cast<std::int64_t>(actor_tag.index))});
    input.push_back({"team", RuleHookValue::from_string(actor_tag.team)});
    input.push_back({"target", RuleHookValue::from_integer(static_cast<std::int64_t>(target_tag.index))});
    input.push_back({"target_team", RuleHookValue::from_string(target_tag.team)});
    input.push_back({"action", RuleHookValue::from_string(action.id.canonical())});
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    core::Status status = core::Status::ok();
    add_attribute_fields(input, reg, actor, "a_", "i_", status);
    if (!status)
      return status;
    RuleHookValue result;
    if (core::Status hook_status = invoke_hook("action_eligible", input, result); !hook_status)
      return hook_status;
    if (result.kind == RuleHookValueKind::boolean)
      return result.boolean ? core::Status::ok()
                            : refused_error("battle.action_not_eligible", "Provider hook rejected action eligibility");
    if (result.kind == RuleHookValueKind::integer && (result.integer == 0 || result.integer == 1))
      return result.integer == 1
               ? core::Status::ok()
               : refused_error("battle.action_not_eligible", "Provider hook rejected action eligibility");
    return validation_error("battle.invalid_hook_output", "action_eligible must return a boolean");
  }

  bool target_affiliation_ok(const ParticipantTag& actor, const ParticipantTag& target,
                             content::BattleTargetMode mode) const noexcept
  {
    if (mode == content::BattleTargetMode::enemy || mode == content::BattleTargetMode::all_enemies)
      return target.alive && actor.team != target.team;
    return target.alive && actor.team == target.team;
  }

  core::Status validate_target_for_action(entt::registry& reg, entt::entity actor, entt::entity target,
                                          const content::BattleActionDefinition& action)
  {
    const ParticipantTag& actor_tag = reg.get<ParticipantTag>(actor);
    const ParticipantTag& target_tag = reg.get<ParticipantTag>(target);
    if (!target_tag.alive)
      return validation_error("battle.invalid_target", "Target participant is not alive");
    if (action.target_mode == content::BattleTargetMode::self)
    {
      if (target != actor)
        return validation_error("battle.invalid_target", "Self-target action requires the actor as target");
      return core::Status::ok();
    }
    if (action.target_mode == content::BattleTargetMode::all_enemies)
      return validation_error("battle.invalid_target", "Multi-target action does not accept one explicit target");
    if (!target_affiliation_ok(actor_tag, target_tag, action.target_mode))
      return validation_error("battle.invalid_target", "Target affiliation is not eligible for this action");
    return core::Status::ok();
  }

  struct ResolvedTargets final
  {
    std::vector<entt::entity> entities{};
  };

  core::Status select_targets(entt::registry& reg, entt::entity actor, const content::BattleActionDefinition& action,
                              std::optional<std::size_t> explicit_target, ResolvedTargets& out)
  {
    const ParticipantTag& actor_tag = reg.get<ParticipantTag>(actor);
    std::vector<entt::entity> all = sorted_participants(reg);
    if (action.target_mode == content::BattleTargetMode::self)
    {
      out.entities = {actor};
      return core::Status::ok();
    }
    if (action.target_mode == content::BattleTargetMode::all_enemies)
    {
      for (entt::entity candidate : all)
        if (reg.get<ParticipantTag>(candidate).alive && reg.get<ParticipantTag>(candidate).team != actor_tag.team)
          out.entities.push_back(candidate);
      if (out.entities.empty())
        return validation_error("battle.no_valid_target", "No living opposing target is available");
      return core::Status::ok();
    }
    if (explicit_target.has_value())
    {
      for (entt::entity candidate : all)
        if (reg.get<ParticipantTag>(candidate).index == *explicit_target)
        {
          if (core::Status status = validate_target_for_action(reg, actor, candidate, action); !status)
            return status;
          out.entities = {candidate};
          return core::Status::ok();
        }
      return validation_error("battle.invalid_target", "Explicit target participant is missing");
    }
    std::vector<std::int64_t> candidates;
    std::vector<entt::entity> candidate_entities;
    for (entt::entity candidate : all)
    {
      const ParticipantTag& tag = reg.get<ParticipantTag>(candidate);
      if (candidate != actor && target_affiliation_ok(actor_tag, tag, action.target_mode))
      {
        candidates.push_back(static_cast<std::int64_t>(tag.index));
        candidate_entities.push_back(candidate);
      }
    }
    if (action.target_mode == content::BattleTargetMode::ally && actor_tag.alive)
    {
      candidates.push_back(static_cast<std::int64_t>(actor_tag.index));
      candidate_entities.push_back(actor);
    }
    if (candidates.empty())
      return validation_error("battle.no_valid_target", "No eligible target is available");
    RuleHookInput input;
    input.push_back({"actor", RuleHookValue::from_integer(static_cast<std::int64_t>(actor_tag.index))});
    input.push_back({"team", RuleHookValue::from_string(actor_tag.team)});
    input.push_back({"action", RuleHookValue::from_string(action.id.canonical())});
    input.push_back({"mode", RuleHookValue::from_string(content::to_string(action.target_mode))});
    input.push_back({"candidates", RuleHookValue::from_integers(candidates)});
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    RuleHookValue result;
    if (core::Status status = invoke_hook("select_targets", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::integers || result.integers.size() != 1u)
      return validation_error("battle.invalid_hook_output", "select_targets must return one target index");
    const std::int64_t selected = result.integers[0];
    for (std::size_t index = 0; index < candidates.size(); ++index)
      if (candidates[index] == selected)
      {
        out.entities = {candidate_entities[index]};
        return core::Status::ok();
      }
    return validation_error("battle.invalid_hook_output", "select_targets returned an ineligible participant index");
  }

  core::Status apply_costs(entt::registry& reg, entt::entity actor, const content::BattleActionDefinition& action)
  {
    const AttributeBag& bag = reg.get<AttributeBag>(actor);
    std::vector<std::pair<std::size_t, std::int64_t>> deduced;
    for (const auto& cost : action.costs)
    {
      std::size_t index = 0;
      bool found = false;
      for (std::size_t i = 0; i < bag.entries.size(); ++i)
        if (bag.entries[i].id == cost.attribute)
        {
          index = i;
          found = true;
          break;
        }
      if (!found)
        return validation_error("battle.invalid_content", "Action cost references an unknown attribute");
      deduced.emplace_back(index, cost.amount);
    }
    // Validate all arithmetic before any mutation.
    std::vector<AttributeBag::Entry> copy = bag.entries;
    for (const auto& [index, amount] : deduced)
    {
      std::int64_t next = 0;
      if (!core::checked_add_i64(copy[index].base, -amount, next))
        return validation_error("battle.arithmetic_overflow", "Action cost underflows signed 64-bit range");
      copy[index].base = std::clamp(next, profile.attributes[index].minimum, profile.attributes[index].maximum);
    }
    AttributeBag& mutable_bag = reg.get<AttributeBag>(actor);
    mutable_bag.entries = std::move(copy);
    for (const auto& [index, amount] : deduced)
      observe("battle.resource_changed", reg.get<ParticipantTag>(actor).slot, profile.attributes[index].id.canonical(),
              -amount);
    return core::Status::ok();
  }

  core::Status apply_status(entt::registry& reg, entt::entity target, const content::ContentId& status_id,
                            std::int64_t turns, const std::string& source_slot)
  {
    const auto* definition = find_status(status_id);
    if (definition == nullptr)
      return validation_error("battle.invalid_content", "Applied status definition is missing");
    const std::int64_t duration = turns > 0 ? turns : definition->duration;
    StatusBag& bag = reg.get<StatusBag>(target);
    const ParticipantTag& tag = reg.get<ParticipantTag>(target);
    for (auto& active : bag.entries)
    {
      if (active.id != status_id)
        continue;
      if (definition->stacking == content::BattleStacking::stack)
      {
        if (bag.entries.size() >= options.limits.max_statuses_per_participant)
          return resource_error("battle.limit_exceeded", "Participant status capacity is exhausted");
        bag.entries.push_back(StatusBag::Entry{status_id, duration});
      }
      else if (definition->stacking == content::BattleStacking::replace)
      {
        active.remaining = duration;
      }
      else
      {
        std::int64_t sum = 0;
        if (!core::checked_add_i64(active.remaining, duration, sum))
          return validation_error("battle.arithmetic_overflow", "Status duration refresh overflows");
        active.remaining = sum;
      }
      trace_event("battle.status_apply:" + tag.slot + ":" + status_id.canonical(), duration);
      observe("battle.status_changed", tag.slot, status_id.canonical(), duration);
      return core::Status::ok();
    }
    if (bag.entries.size() >= options.limits.max_statuses_per_participant)
      return resource_error("battle.limit_exceeded", "Participant status capacity is exhausted");
    bag.entries.push_back(StatusBag::Entry{status_id, duration});
    trace_event("battle.status_apply:" + tag.slot + ":" + status_id.canonical(), duration);
    observe("battle.status_changed", tag.slot, status_id.canonical(), duration);
    (void)source_slot;
    return core::Status::ok();
  }

  core::Status check_defeats(entt::registry& reg)
  {
    for (entt::entity entity : sorted_participants(reg))
    {
      ParticipantTag& tag = reg.get<ParticipantTag>(entity);
      if (!tag.alive)
        continue;
      const AttributeBag& bag = reg.get<AttributeBag>(entity);
      bool defeated = false;
      for (std::size_t index = 0; index < bag.entries.size(); ++index)
      {
        if (!profile.attributes[index].defeat_at_minimum)
          continue;
        if (bag.entries[index].base <= profile.attributes[index].minimum)
        {
          defeated = true;
          break;
        }
      }
      if (!defeated)
        continue;
      tag.alive = false;
      PendingActionComponent& pending = reg.get<PendingActionComponent>(entity);
      if (pending.pending)
      {
        pending = PendingActionComponent{};
        if (active_pending_actions > 0)
          --active_pending_actions;
      }
      reg.get<StatusBag>(entity).entries.clear();
      trace_event("battle.defeat:" + tag.slot, static_cast<std::int64_t>(tag.index));
      observe("battle.defeated", tag.slot, {}, static_cast<std::int64_t>(tag.index));
    }
    return core::Status::ok();
  }

  core::Status movement_hook(entt::registry& reg, entt::entity actor, const content::BattleActionDefinition* action,
                             std::int64_t& dx, std::int64_t& dy)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(actor);
    const PositionComponent& position = reg.get<PositionComponent>(actor);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::from_integer(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::from_string(tag.team)});
    input.push_back({"x", RuleHookValue::from_integer(position.x)});
    input.push_back({"y", RuleHookValue::from_integer(position.y)});
    input.push_back({"dx", RuleHookValue::from_integer(dx)});
    input.push_back({"dy", RuleHookValue::from_integer(dy)});
    input.push_back({"action", RuleHookValue::from_string(action == nullptr ? "none" : action->id.canonical())});
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    RuleHookValue result;
    if (core::Status status = invoke_hook("movement_policy", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::integers)
      return validation_error("battle.invalid_hook_output", "movement_policy must return an integer list");
    if (result.integers.empty())
      return refused_error("battle.movement_refused", "Provider movement hook refused the movement");
    if (result.integers.size() != 2u)
      return validation_error("battle.invalid_hook_output", "movement_policy must return [dx, dy] or []");
    dx = result.integers[0];
    dy = result.integers[1];
    return core::Status::ok();
  }

  core::Status apply_position(entt::registry& reg, entt::entity actor, std::int64_t dx, std::int64_t dy)
  {
    PositionComponent& position = reg.get<PositionComponent>(actor);
    std::int64_t next_x = 0;
    std::int64_t next_y = 0;
    if (!core::checked_add_i64(position.x, dx, next_x) || !core::checked_add_i64(position.y, dy, next_y))
      return validation_error("battle.arithmetic_overflow", "Movement position overflows");
    if (next_x < -1024 || next_x > 1024 || next_y < -1024 || next_y > 1024)
      return validation_error("battle.invalid_movement", "Movement leaves the bounded logical battle plane");
    position.x = next_x;
    position.y = next_y;
    const ParticipantTag& tag = reg.get<ParticipantTag>(actor);
    trace_event("battle.move:" + tag.slot, next_x);
    observe("battle.moved", tag.slot, {}, next_x * 4096 + next_y);
    return core::Status::ok();
  }

  core::Status initialize_participants()
  {
    entt::registry& reg = registry();
    sim::EntityId root;
    if (core::Status status = simulation.create_entity(root); !status)
      return status;
    controller_handle = root;
    entt::entity root_entity = entt::null;
    if (core::Status status = resolve_participant(root, root_entity); !status)
      return status;
    reg.emplace<BattleStateComponent>(root_entity, BattleStateComponent{0, false, false, false});
    std::size_t party_members = 0;
    for (const auto& declaration : encounter.participants)
      if (declaration.team == profile.player_team)
        ++party_members;
    if (party_members > profile.party_max_active)
      return validation_error("battle.party_limit_exceeded",
                              "Encounter party members exceed the authored active-party limit");

    for (std::size_t index = 0; index < encounter.participants.size(); ++index)
    {
      const auto& declaration = encounter.participants[index];
      const auto* character = find_character(declaration.character);
      if (character == nullptr)
        return validation_error("battle.invalid_content", "Encounter participant character is missing");
      sim::EntityId handle;
      if (core::Status status = simulation.create_entity(handle); !status)
        return status;
      entt::entity entity = entt::null;
      if (core::Status status = resolve_participant(handle, entity); !status)
        return status;
      entity_order.push_back(handle);
      reg.emplace<ParticipantTag>(entity, ParticipantTag{index, declaration.slot, declaration.character,
                                                         declaration.team, declaration.controller, true});
      reg.emplace<PositionComponent>(entity, PositionComponent{declaration.x, declaration.y});
      AttributeBag attributes;
      for (const auto& attribute : profile.attributes)
        attributes.entries.push_back(AttributeBag::Entry{attribute.id, attribute.initial});
      for (const auto& delta : character->attributes)
      {
        auto* entry = attribute_entry(attributes, delta.attribute);
        if (entry == nullptr)
          return validation_error("battle.invalid_content", "Character attribute is missing from profile");
        const auto* definition = find_attribute(delta.attribute);
        if (delta.amount < definition->minimum || delta.amount > definition->maximum)
          return validation_error("battle.invalid_content", "Character attribute value is outside declared bounds");
        entry->base = delta.amount;
      }
      reg.emplace<AttributeBag>(entity, std::move(attributes));
      reg.emplace<StatusBag>(entity);
      EquipmentBag equipment;
      equipment.equipped = declaration.equipment.empty() ? character->equipment : declaration.equipment;
      std::sort(equipment.equipped.begin(), equipment.equipped.end(),
                [](const content::ContentId& first, const content::ContentId& second)
                { return first.canonical() < second.canonical(); });
      reg.emplace<EquipmentBag>(entity, std::move(equipment));
      reg.emplace<LoadoutComponent>(entity, LoadoutComponent{character->actions});
      reg.emplace<ReadinessComponent>(entity, ReadinessComponent{profile.initial_readiness, false});
      reg.emplace<PendingActionComponent>(entity);

      RuleHookInput input;
      input.push_back({"participant", RuleHookValue::from_integer(static_cast<std::int64_t>(index))});
      input.push_back({"team", RuleHookValue::from_string(declaration.team)});
      input.push_back({"character", RuleHookValue::from_string(declaration.character.canonical())});
      input.push_back({"tick", RuleHookValue::from_integer(0)});
      core::Status status = core::Status::ok();
      add_attribute_fields(input, reg, entity, "a_", "i_", status);
      if (!status)
        return status;
      RuleHookValue result;
      if (core::Status hook = invoke_hook("initialize", input, result); !hook)
        return hook;
      if (result.kind != RuleHookValueKind::integer)
        return validation_error("battle.invalid_hook_output", "initialize must return an integer readiness adjustment");
      std::int64_t readiness = 0;
      if (!core::checked_add_i64(reg.get<ReadinessComponent>(entity).readiness, result.integer, readiness) ||
          readiness < 0)
        return validation_error("battle.arithmetic_overflow", "Initialize readiness adjustment is invalid");
      reg.get<ReadinessComponent>(entity).readiness = readiness;
      trace_event("battle.participant:" + declaration.slot, static_cast<std::int64_t>(index));
      observe("battle.participant", declaration.slot, declaration.team, static_cast<std::int64_t>(index));
    }
    return core::Status::ok();
  }

  core::Status call_schedule_gain(entt::registry& reg, entt::entity entity, std::int64_t& gain)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::from_integer(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::from_string(tag.team)});
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    input.push_back({"round", RuleHookValue::from_integer(reg.get<BattleStateComponent>(controller_entity()).round)});
    core::Status status = core::Status::ok();
    add_attribute_fields(input, reg, entity, "a_", "i_", status);
    if (!status)
      return status;
    RuleHookValue result;
    if (core::Status hook = invoke_hook("schedule_gain", input, result); !hook)
      return hook;
    if (result.kind != RuleHookValueKind::integer || result.integer <= 0)
      return validation_error("battle.invalid_hook_output", "schedule_gain must return a positive integer");
    gain = result.integer;
    return core::Status::ok();
  }

  entt::entity controller_entity() const
  {
    entt::entity entity = entt::null;
    (void)resolve_participant(controller_handle, entity);
    return entity;
  }

  core::Status validate_decision(entt::registry& reg, entt::entity actor, const std::vector<std::int64_t>& choice,
                                 const content::BattleActionDefinition*& action_out,
                                 std::optional<std::size_t>& target_out)
  {
    if (choice.size() != 2u)
      return validation_error("battle.invalid_enemy_decision",
                              "enemy_decision must return [action-index, target-index]");
    const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
    if (choice[0] < 0 || static_cast<std::size_t>(choice[0]) >= loadout.size())
      return validation_error("battle.invalid_enemy_decision", "enemy_decision selected an invalid action index");
    const auto* action = find_action(loadout[static_cast<std::size_t>(choice[0])]);
    if (action == nullptr)
      return validation_error("battle.invalid_enemy_decision", "Selected action definition is missing");
    if (choice[1] < -1 || choice[1] > static_cast<std::int64_t>(entity_order.size() - 1u))
      return validation_error("battle.invalid_enemy_decision", "enemy_decision selected an invalid target index");
    if (action->target_mode == content::BattleTargetMode::enemy ||
        action->target_mode == content::BattleTargetMode::ally)
    {
      if (choice[1] < 0)
        return validation_error("battle.invalid_enemy_decision", "Selected action requires an explicit target");
      target_out = static_cast<std::size_t>(choice[1]);
    }
    else
    {
      target_out.reset();
    }
    action_out = action;
    return core::Status::ok();
  }

  core::Status complete_outcome(entt::registry& reg, const std::string& token)
  {
    const content::BattleOutcomeDefinition* outcome_def = nullptr;
    for (const auto& candidate : profile.outcomes)
      if (candidate.token == token)
        outcome_def = &candidate;
    if (outcome_def == nullptr)
      return validation_error("battle.invalid_outcome",
                              "Provider returned an undeclared outcome token '" + token + "'");
    BattleOutcome result;
    result.provider = provider_id;
    result.encounter = encounter_id;
    result.outcome = token;
    result.success = outcome_def->success;
    result.battle_token = std::string("bt-") + std::to_string(options.seed) + "-" +
                          hex_u64(core::fnv1a64(provider_id.canonical() + "|" + encounter_id.canonical() + "|" +
                                                options.battle_id + "|" + std::to_string(options.seed) + "|" + token));

    std::vector<std::int64_t> reward_bases;
    for (const auto& reward : encounter.rewards)
      reward_bases.push_back(reward.base);
    auto append_team_fields = [&](RuleHookInput& input)
    {
      std::set<std::string> teams;
      for (entt::entity entity : sorted_participants(reg))
        teams.insert(reg.get<ParticipantTag>(entity).team);
      for (const std::string& team : teams)
      {
        std::int64_t alive = 0;
        for (entt::entity entity : sorted_participants(reg))
        {
          const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
          if (tag.team == team && tag.alive)
            ++alive;
        }
        input.push_back({"alive_" + team, RuleHookValue::from_integer(alive)});
      }
      input.push_back({"team_count", RuleHookValue::from_integer(static_cast<std::int64_t>(teams.size()))});
    };

    if (!encounter.rewards.empty())
    {
      RuleHookInput input;
      input.push_back({"outcome", RuleHookValue::from_string(token)});
      input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
      input.push_back({"round", RuleHookValue::from_integer(reg.get<BattleStateComponent>(controller_entity()).round)});
      input.push_back(
        {"reward_count", RuleHookValue::from_integer(static_cast<std::int64_t>(encounter.rewards.size()))});
      append_team_fields(input);
      for (std::size_t index = 0; index < encounter.rewards.size(); ++index)
        input.push_back(
          {"reward_" + encounter.rewards[index].token, RuleHookValue::from_integer(encounter.rewards[index].base)});
      RuleHookValue values;
      if (core::Status status = invoke_hook("reward_calculate", input, values); !status)
        return status;
      if (values.kind != RuleHookValueKind::integers || values.integers.size() != encounter.rewards.size())
        return validation_error("battle.invalid_hook_output",
                                "reward_calculate must return one integer per encounter reward");
      for (std::size_t index = 0; index < encounter.rewards.size(); ++index)
      {
        if (values.integers[index] < 0)
          return validation_error("battle.invalid_hook_output", "Reward amount must be nonnegative");
        BattleReward reward;
        reward.token = encounter.rewards[index].token;
        reward.counter = encounter.rewards[index].counter;
        reward.amount = values.integers[index];
        trace_event("battle.reward:" + reward.token, reward.amount);
        observe("battle.reward", reward.token, reward.counter.target.canonical(), reward.amount);
        result.rewards.push_back(std::move(reward));
      }
    }

    if (!encounter.consequences.empty())
    {
      RuleHookInput input;
      input.push_back({"outcome", RuleHookValue::from_string(token)});
      input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
      input.push_back({"round", RuleHookValue::from_integer(reg.get<BattleStateComponent>(controller_entity()).round)});
      input.push_back(
        {"consequence_count", RuleHookValue::from_integer(static_cast<std::int64_t>(encounter.consequences.size()))});
      append_team_fields(input);
      for (const auto& reward : result.rewards)
        input.push_back({"reward_" + reward.token, RuleHookValue::from_integer(reward.amount)});
      RuleHookValue flags;
      if (core::Status status = invoke_hook("campaign_consequence", input, flags); !status)
        return status;
      if (flags.kind != RuleHookValueKind::integers || flags.integers.size() != encounter.consequences.size())
        return validation_error("battle.invalid_hook_output",
                                "campaign_consequence must return one 0/1 value per consequence");
      for (std::size_t index = 0; index < encounter.consequences.size(); ++index)
      {
        if (flags.integers[index] != 0 && flags.integers[index] != 1)
          return validation_error("battle.invalid_hook_output", "Consequence selection must be 0 or 1");
        if (flags.integers[index] == 1)
        {
          BattleConsequence consequence;
          consequence.token = encounter.consequences[index].token;
          consequence.flag = encounter.consequences[index].flag;
          consequence.value = encounter.consequences[index].value;
          trace_event("battle.consequence:" + consequence.token, consequence.value ? 1 : 0);
          observe("battle.consequence", consequence.token, consequence.flag.target.canonical(),
                  consequence.value ? 1 : 0);
          result.consequences.push_back(std::move(consequence));
        }
      }
    }

    std::int64_t progression_xp = 0;
    for (std::size_t index = 0; index < result.rewards.size(); ++index)
      if (encounter.rewards[index].progression)
      {
        std::int64_t sum = 0;
        if (!core::checked_add_i64(progression_xp, result.rewards[index].amount, sum))
          return validation_error("battle.arithmetic_overflow", "Progression experience sum overflows");
        progression_xp = sum;
      }
    if (progression_xp > 0)
    {
      std::set<content::ContentId> granted;
      for (entt::entity entity : sorted_participants(reg))
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (tag.alive && tag.team == profile.player_team && granted.insert(tag.character).second)
          result.progression.push_back(BattleProgressionGrant{tag.character, progression_xp});
      }
    }

    for (entt::entity entity : sorted_participants(reg))
    {
      PendingActionComponent& pending = reg.get<PendingActionComponent>(entity);
      if (pending.pending)
      {
        pending = PendingActionComponent{};
        trace_event("battle.pending_invalidated:" + reg.get<ParticipantTag>(entity).slot, 1);
      }
    }
    active_pending_actions = 0;
    BattleStateComponent& state = reg.get<BattleStateComponent>(controller_entity());
    state.completed = true;
    lifecycle = BattleLifecycle::completed;
    outcome = std::move(result);
    trace_event("battle.completed:" + token, outcome->success ? 1 : 0);
    observe("battle.completed", token, {}, outcome->success ? 1 : 0);
    return core::Status::ok();
  }

  core::Status process_statuses(entt::registry& reg)
  {
    for (entt::entity entity : sorted_participants(reg))
    {
      ParticipantTag& tag = reg.get<ParticipantTag>(entity);
      if (!tag.alive)
        continue;
      StatusBag& bag = reg.get<StatusBag>(entity);
      for (std::size_t index = 0; index < bag.entries.size();)
      {
        const content::ContentId status_id = bag.entries[index].id;
        const std::int64_t initial_remaining = bag.entries[index].remaining;
        const content::BattleStatusDefinition* definition = find_status(status_id);
        if (definition == nullptr)
          return validation_error("battle.invalid_content", "Active status definition is missing");
        RuleHookInput input;
        input.push_back({"participant", RuleHookValue::from_integer(static_cast<std::int64_t>(tag.index))});
        input.push_back({"team", RuleHookValue::from_string(tag.team)});
        input.push_back({"status", RuleHookValue::from_string(status_id.canonical())});
        input.push_back({"remaining", RuleHookValue::from_integer(initial_remaining)});
        input.push_back({"status_index", RuleHookValue::from_integer(static_cast<std::int64_t>(index))});
        input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
        input.push_back(
          {"round", RuleHookValue::from_integer(reg.get<BattleStateComponent>(controller_entity()).round)});
        core::Status attr_status = core::Status::ok();
        add_attribute_fields(input, reg, entity, "a_", "i_", attr_status);
        if (!attr_status)
          return attr_status;
        RuleHookValue result;
        if (core::Status hook = invoke_hook("status_process", input, result); !hook)
          return hook;
        if (result.kind != RuleHookValueKind::integers)
          return validation_error("battle.invalid_hook_output", "status_process must return an integer list");
        if (core::Status valid = validate_flat_deltas(result.integers, options.limits.max_deltas_per_hook_output);
            !valid)
          return valid;
        for (const auto& periodic : definition->periodic)
        {
          std::size_t attr_index = 0;
          bool found = false;
          for (std::size_t i = 0; i < profile.attributes.size(); ++i)
            if (profile.attributes[i].id == periodic.attribute)
            {
              attr_index = i;
              found = true;
              break;
            }
          if (!found)
            return validation_error("battle.invalid_content", "Status periodic attribute is missing");
          if (core::Status status = apply_attribute_delta(reg, entity, attr_index, periodic.amount); !status)
            return status;
        }
        if (core::Status status =
              apply_flat_deltas(reg, entity, result.integers, options.limits.max_deltas_per_hook_output);
            !status)
          return status;
        if (core::Status status = check_defeats(reg); !status)
          return status;
        bag = reg.get<StatusBag>(entity);
        if (!tag.alive)
          break;
        if (index >= bag.entries.size() || bag.entries[index].id != status_id ||
            bag.entries[index].remaining != initial_remaining)
        {
          ++index;
          continue;
        }
        --bag.entries[index].remaining;
        if (bag.entries[index].remaining <= 0)
        {
          trace_event("battle.status_expire:" + tag.slot + ":" + status_id.canonical(), 0);
          observe("battle.status_expired", tag.slot, status_id.canonical(), 0);
          bag.entries.erase(bag.entries.begin() + static_cast<std::ptrdiff_t>(index));
        }
        else
          ++index;
      }
    }
    return core::Status::ok();
  }

  core::Status evaluate_victory(entt::registry& reg)
  {
    RuleHookInput input;
    input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
    input.push_back({"round", RuleHookValue::from_integer(reg.get<BattleStateComponent>(controller_entity()).round)});
    std::set<std::string> teams;
    for (entt::entity entity : sorted_participants(reg))
      teams.insert(reg.get<ParticipantTag>(entity).team);
    for (const std::string& team : teams)
    {
      std::int64_t alive = 0;
      for (entt::entity entity : sorted_participants(reg))
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (tag.team == team && tag.alive)
          ++alive;
      }
      input.push_back({"alive_" + team, RuleHookValue::from_integer(alive)});
    }
    input.push_back({"team_count", RuleHookValue::from_integer(static_cast<std::int64_t>(teams.size()))});
    RuleHookValue result;
    if (core::Status hook = invoke_hook("victory_evaluate", input, result); !hook)
      return hook;
    if (result.kind != RuleHookValueKind::string)
      return validation_error("battle.invalid_hook_output", "victory_evaluate must return an outcome token string");
    if (result.text.empty() || result.text == "continue")
      return core::Status::ok();
    return complete_outcome(reg, result.text);
  }

  core::Status resolve_turn(entt::registry& reg)
  {
    std::vector<entt::entity> participants = sorted_participants(reg);
    BattleStateComponent& state = reg.get<BattleStateComponent>(controller_entity());
    if (profile.scheduling == content::BattleScheduling::atb)
    {
      for (entt::entity entity : participants)
      {
        ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (!tag.alive)
          continue;
        std::int64_t gain = 0;
        if (core::Status status = call_schedule_gain(reg, entity, gain); !status)
          return status;
        ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
        std::int64_t next = 0;
        if (!core::checked_add_i64(readiness.readiness, gain, next))
          return validation_error("battle.arithmetic_overflow", "Readiness accumulation overflows");
        readiness.readiness = next;
      }
    }
    else
    {
      bool any_unacted = false;
      for (entt::entity entity : participants)
        if (reg.get<ParticipantTag>(entity).alive && !reg.get<ReadinessComponent>(entity).acted)
          any_unacted = true;
      if (!state.round_open || !any_unacted)
      {
        ++state.round;
        state.round_open = true;
        for (entt::entity entity : participants)
        {
          ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
          readiness.acted = false;
          if (reg.get<ParticipantTag>(entity).alive)
          {
            std::int64_t initiative = 0;
            if (core::Status status = call_schedule_gain(reg, entity, initiative); !status)
              return status;
            readiness.readiness = initiative;
          }
        }
        trace_event("battle.round", static_cast<std::int64_t>(state.round));
        observe("battle.round", {}, {}, static_cast<std::int64_t>(state.round));
      }
    }

    entt::entity actor = entt::null;
    if (profile.scheduling == content::BattleScheduling::atb)
    {
      for (entt::entity entity : participants)
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        const ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
        if (!tag.alive || readiness.readiness < profile.ready_threshold)
          continue;
        if (actor == entt::null || readiness.readiness > reg.get<ReadinessComponent>(actor).readiness)
          actor = entity;
      }
    }
    else
    {
      for (entt::entity entity : participants)
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        const ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
        if (!tag.alive || readiness.acted)
          continue;
        if (actor == entt::null || readiness.readiness > reg.get<ReadinessComponent>(actor).readiness)
          actor = entity;
      }
    }
    if (actor == entt::null)
    {
      if (core::Status status = process_statuses(reg); !status)
        return status;
      return evaluate_victory(reg);
    }
    const ParticipantTag& actor_tag = reg.get<ParticipantTag>(actor);
    trace_event("battle.ready:" + actor_tag.slot, reg.get<ReadinessComponent>(actor).readiness);
    observe("battle.ready", actor_tag.slot, {}, reg.get<ReadinessComponent>(actor).readiness);
    if (prevented_by_status(reg, actor))
    {
      ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
      if (profile.scheduling == content::BattleScheduling::atb)
        readiness.readiness = profile.ready_reset;
      else
        readiness.acted = true;
      trace_event("battle.action_blocked:" + actor_tag.slot, 0);
      observe("battle.action_blocked", actor_tag.slot, {}, 0);
      if (core::Status status = process_statuses(reg); !status)
        return status;
      return evaluate_victory(reg);
    }

    const content::BattleActionDefinition* action = nullptr;
    std::optional<std::size_t> explicit_target;
    const bool enemy = actor_tag.controller == content::BattleController::enemy;
    if (enemy)
    {
      const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
      RuleHookInput input;
      input.push_back({"actor", RuleHookValue::from_integer(static_cast<std::int64_t>(actor_tag.index))});
      input.push_back({"team", RuleHookValue::from_string(actor_tag.team)});
      input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
      input.push_back({"round", RuleHookValue::from_integer(state.round)});
      input.push_back({"action_count", RuleHookValue::from_integer(static_cast<std::int64_t>(loadout.size()))});
      for (std::size_t index = 0; index < loadout.size(); ++index)
        input.push_back({"action_" + std::to_string(index), RuleHookValue::from_string(local_token(loadout[index]))});
      input.push_back(
        {"participant_count", RuleHookValue::from_integer(static_cast<std::int64_t>(participants.size()))});
      std::vector<std::int64_t> candidates;
      for (entt::entity candidate : participants)
      {
        const ParticipantTag& candidate_tag = reg.get<ParticipantTag>(candidate);
        if (candidate_tag.alive && candidate_tag.team != actor_tag.team)
          candidates.push_back(static_cast<std::int64_t>(candidate_tag.index));
      }
      input.push_back({"candidates", RuleHookValue::from_integers(std::move(candidates))});
      core::Status attr_status = core::Status::ok();
      add_attribute_fields(input, reg, actor, "a_", "i_", attr_status);
      if (!attr_status)
        return attr_status;
      RuleHookValue choice;
      if (core::Status status = invoke_hook("enemy_decision", input, choice); !status)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
        return status;
      }
      if (choice.kind != RuleHookValueKind::integers)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
        return validation_error("battle.invalid_enemy_decision", "enemy_decision must return an integer list");
      }
      if (core::Status status = validate_decision(reg, actor, choice.integers, action, explicit_target); !status)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
        return status;
      }
    }
    else
    {
      PendingActionComponent& pending = reg.get<PendingActionComponent>(actor);
      if (pending.pending)
      {
        action = find_action(pending.action);
        explicit_target = pending.target;
        pending = PendingActionComponent{};
        if (active_pending_actions > 0)
          --active_pending_actions;
      }
      else
      {
        const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
        for (const content::ContentId& candidate_id : loadout)
        {
          const auto* candidate = find_action(candidate_id);
          if (candidate == nullptr)
            continue;
          if (check_cost(reg, actor, *candidate))
          {
            action = candidate;
            break;
          }
        }
        if (action == nullptr)
        {
          ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
          if (profile.scheduling == content::BattleScheduling::atb)
            readiness.readiness = profile.ready_reset;
          else
            readiness.acted = true;
          trace_event("battle.action_skipped:" + actor_tag.slot, 0);
          observe("battle.action_skipped", actor_tag.slot, {}, 0);
          if (core::Status status = process_statuses(reg); !status)
            return status;
          return evaluate_victory(reg);
        }
      }
      if (action == nullptr)
        return validation_error("battle.invalid_action", "Staged action definition is missing");
    }

    // Validate native eligibility and costs before target selection hook or mutations.
    if (core::Status status = check_cost(reg, actor, *action); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
      }
      return status;
    }
    Impl::ResolvedTargets targets;
    if (core::Status status = select_targets(reg, actor, *action, explicit_target, targets); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
      }
      return status;
    }
    if (core::Status status = action_eligible_hook(reg, actor, targets.entities.front(), *action); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::failed;
      }
      return status;
    }

    std::uint64_t roll = 0;
    if (action->roll_bound > 0)
    {
      sim::SimulationContext* context = active_context;
      if (context == nullptr)
        return validation_error("battle.invalid_state", "Battle tick context is unavailable");
      if (core::Status status = context->draw_bounded("battle", static_cast<std::uint64_t>(action->roll_bound), roll);
          !status)
        return status;
      ++rng_draws;
      trace_event("battle.roll:" + action->id.canonical(), static_cast<std::int64_t>(roll));
      observe("battle.rng_draw", action->id.canonical(), "battle", static_cast<std::int64_t>(roll));
    }

    for (entt::entity selected : targets.entities)
      observe("battle.target_selected", actor_tag.slot, reg.get<ParticipantTag>(selected).slot,
              static_cast<std::int64_t>(reg.get<ParticipantTag>(selected).index));
    // Precompute all target hook outputs and movement before mutation.
    struct TargetPlan final
    {
      entt::entity target{};
      std::vector<std::int64_t> base_deltas{};
      std::vector<std::int64_t> hook_deltas{};
    };
    std::vector<TargetPlan> plans;
    for (entt::entity target : targets.entities)
    {
      const ParticipantTag& target_tag = reg.get<ParticipantTag>(target);
      TargetPlan plan;
      plan.target = target;
      for (const auto& delta : action->base_deltas)
      {
        std::size_t index = 0;
        bool found = false;
        for (std::size_t i = 0; i < profile.attributes.size(); ++i)
          if (profile.attributes[i].id == delta.attribute)
          {
            index = i;
            found = true;
            break;
          }
        if (!found)
          return validation_error("battle.invalid_content", "Action base delta attribute is missing");
        plan.base_deltas.push_back(static_cast<std::int64_t>(index));
        plan.base_deltas.push_back(delta.amount);
      }
      RuleHookInput input;
      input.push_back({"actor", RuleHookValue::from_integer(static_cast<std::int64_t>(actor_tag.index))});
      input.push_back({"team", RuleHookValue::from_string(actor_tag.team)});
      input.push_back({"action", RuleHookValue::from_string(action->id.canonical())});
      input.push_back({"target", RuleHookValue::from_integer(static_cast<std::int64_t>(target_tag.index))});
      input.push_back({"target_team", RuleHookValue::from_string(target_tag.team)});
      input.push_back({"actor_x", RuleHookValue::from_integer(reg.get<PositionComponent>(actor).x)});
      input.push_back({"actor_y", RuleHookValue::from_integer(reg.get<PositionComponent>(actor).y)});
      input.push_back({"target_x", RuleHookValue::from_integer(reg.get<PositionComponent>(target).x)});
      input.push_back({"target_y", RuleHookValue::from_integer(reg.get<PositionComponent>(target).y)});
      input.push_back({"roll", RuleHookValue::from_integer(static_cast<std::int64_t>(roll))});
      input.push_back({"tick", RuleHookValue::from_integer(static_cast<std::int64_t>(simulation.current_tick()))});
      input.push_back({"round", RuleHookValue::from_integer(state.round)});
      input.push_back({"status_count", RuleHookValue::from_integer(
                                         static_cast<std::int64_t>(reg.get<StatusBag>(target).entries.size()))});
      core::Status attr_status = core::Status::ok();
      add_attribute_fields(input, reg, actor, "a_", "i_", attr_status);
      if (!attr_status)
        return attr_status;
      add_attribute_fields(input, reg, target, "t_", "t_i_", attr_status);
      if (!attr_status)
        return attr_status;
      RuleHookValue result;
      if (core::Status status = invoke_hook("resolve_action", input, result); !status)
        return status;
      if (result.kind != RuleHookValueKind::integers)
        return validation_error("battle.invalid_hook_output", "resolve_action must return an integer list");
      if (core::Status valid = validate_flat_deltas(result.integers, options.limits.max_deltas_per_hook_output); !valid)
        return valid;
      plan.hook_deltas = result.integers;
      plans.push_back(std::move(plan));
    }

    std::int64_t move_dx = action->move_dx;
    std::int64_t move_dy = action->move_dy;
    bool move_refused = false;
    if (move_dx != 0 || move_dy != 0)
    {
      const core::Status move_status = movement_hook(reg, actor, action, move_dx, move_dy);
      if (!move_status)
      {
        if (move_status.diagnostics().front().code == "battle.movement_refused")
          move_refused = true;
        else
          return move_status;
      }
    }

    if (core::Status status = apply_costs(reg, actor, *action); !status)
      return status;
    for (const TargetPlan& plan : plans)
    {
      if (core::Status status =
            apply_flat_deltas(reg, plan.target, plan.base_deltas, options.limits.max_deltas_per_hook_output);
          !status)
        return status;
      if (core::Status status =
            apply_flat_deltas(reg, plan.target, plan.hook_deltas, options.limits.max_deltas_per_hook_output);
          !status)
        return status;
    }
    for (const TargetPlan& plan : plans)
    {
      if (!action->applies_status.has_value())
        break;
      if (core::Status status =
            apply_status(reg, plan.target, *action->applies_status, action->status_turns, actor_tag.slot);
          !status)
        return status;
    }
    if (move_dx != 0 || move_dy != 0)
    {
      if (move_refused)
      {
        trace_event("battle.movement_refused:" + actor_tag.slot, 0);
        observe("battle.movement_refused", actor_tag.slot, action->id.canonical(), 0);
      }
      else if (core::Status status = apply_position(reg, actor, move_dx, move_dy); !status)
        return status;
    }
    if (core::Status status = check_defeats(reg); !status)
      return status;
    ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
    if (profile.scheduling == content::BattleScheduling::atb)
      readiness.readiness = profile.ready_reset;
    else
      readiness.acted = true;
    trace_event("battle.action_resolve:" + actor_tag.slot + ":" + action->id.canonical(),
                static_cast<std::int64_t>(plans.size()));
    observe("battle.action_resolved", actor_tag.slot, action->id.canonical(), static_cast<std::int64_t>(plans.size()));
    if (core::Status status = process_statuses(reg); !status)
      return status;
    return evaluate_victory(reg);
  }

  sim::SimulationContext* active_context{nullptr};

  core::Status run_tick(sim::SimulationContext& context)
  {
    if (lifecycle != BattleLifecycle::active)
      return refused_error("battle.not_active", "Battle session is not active");
    if (simulation.current_tick() >= options.limits.max_ticks)
    {
      lifecycle = BattleLifecycle::failed;
      return resource_error("battle.tick_limit_exceeded", "Battle tick limit is exhausted");
    }
    hook_calls_this_tick = 0;
    active_context = &context;
    struct ContextGuard final
    {
      sim::SimulationContext** slot;
      ~ContextGuard() { *slot = nullptr; }
    } guard{&active_context};
    entt::registry& reg = ComponentRegistry::registry(context.entities());
    if (!lifecycle_active_guard())
      return refused_error("battle.not_active", "Battle session is not active");
    core::Status status = resolve_turn(reg);
    (void)context;
    return status;
  }

  bool lifecycle_active_guard() const noexcept { return lifecycle == BattleLifecycle::active; }

  void emit_semantic(std::string& out) const
  {
    out += "battle-v1\nprovider=" + provider_id.canonical() + " version=" + std::to_string(profile.provider_version) +
           " tag=" + profile.provider_tag + "\n";
    out += "encounter=" + encounter_id.canonical() + " lifecycle=" + to_string(lifecycle) + "\n";
    out += "tick=" + std::to_string(simulation.current_tick()) + " round=" + std::to_string(round_value()) + "\n";
    out += "seed=" + std::to_string(options.seed) + " rng_draws=" + std::to_string(rng_draws) + "\n";
    std::uint64_t rng_state = 0;
    if (simulation.rng().state("battle", rng_state))
      out += "rng_state=" + hex_u64(rng_state) + "\n";
    for (const BattleParticipantInfo& info : const_cast<Impl*>(this)->build_participants())
    {
      out +=
        "participant=" + info.slot + " index=" + std::to_string(info.index) + " char=" + info.character.canonical() +
        " team=" + info.team + " ctrl=" + content::to_string(info.controller) + " alive=" + (info.alive ? "1" : "0") +
        " pos=" + std::to_string(info.x) + "," + std::to_string(info.y) + " ready=" + std::to_string(info.readiness) +
        " acted=" + (info.acted ? "1" : "0") +
        " pending=" + (info.pending_action.has_value() ? info.pending_action->canonical() : std::string("none")) + "\n";
      for (const auto& attribute : info.attributes)
        out += "  attr=" + attribute.id.canonical() + " base=" + std::to_string(attribute.value) +
               " eff=" + std::to_string(attribute.effective) + "\n";
      for (const auto& status : info.statuses)
        out += "  status=" + status.id.canonical() + " remaining=" + std::to_string(status.remaining) + "\n";
      for (const auto& equipped : info.equipment)
        out += "  equip=" + equipped.canonical() + "\n";
    }
    for (const BattleObservation& observation : observations)
      out += "obs=" + observation.kind + ":" + observation.subject + ":" + observation.key + "=" +
             std::to_string(observation.value) + "\n";
    if (outcome.has_value())
    {
      out += "outcome=" + outcome->outcome + " success=" + (outcome->success ? "1" : "0") +
             " token=" + outcome->battle_token + "\n";
      for (const auto& reward : outcome->rewards)
        out += "  reward=" + reward.token + ":" + reward.counter.target.canonical() + "=" +
               std::to_string(reward.amount) + "\n";
      for (const auto& consequence : outcome->consequences)
        out += "  consequence=" + consequence.token + ":" + consequence.flag.target.canonical() + "=" +
               (consequence.value ? "1" : "0") + "\n";
      for (const auto& grant : outcome->progression)
        out += "  progression=" + grant.character.canonical() + "=" + std::to_string(grant.experience) + "\n";
    }
  }

  std::size_t participant_count_internal() const noexcept { return entity_order.size(); }

  std::vector<BattleParticipantInfo> build_participants()
  {
    std::vector<BattleParticipantInfo> result;
    if (controller_handle == sim::EntityId{})
      return result;
    entt::registry& reg = registry();
    hook_calls_this_tick = 0;
    for (entt::entity entity : sorted_participants(reg))
    {
      const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
      const PositionComponent& position = reg.get<PositionComponent>(entity);
      const AttributeBag& attributes = reg.get<AttributeBag>(entity);
      const StatusBag& statuses = reg.get<StatusBag>(entity);
      const EquipmentBag& equipment = reg.get<EquipmentBag>(entity);
      const LoadoutComponent& loadout = reg.get<LoadoutComponent>(entity);
      const ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
      const PendingActionComponent& pending = reg.get<PendingActionComponent>(entity);
      BattleParticipantInfo info;
      info.handle = entity_order[tag.index];
      info.index = tag.index;
      info.slot = tag.slot;
      info.character = tag.character;
      info.team = tag.team;
      info.controller = tag.controller;
      info.alive = tag.alive;
      info.x = position.x;
      info.y = position.y;
      info.readiness = readiness.readiness;
      info.acted = readiness.acted;
      info.action_pending = pending.pending;
      if (pending.pending)
        info.pending_action = pending.action;
      for (std::size_t index = 0; index < attributes.entries.size(); ++index)
      {
        BattleAttributeValue value;
        value.id = attributes.entries[index].id;
        value.value = attributes.entries[index].base;
        std::int64_t effective = value.value;
        const core::Status status = effective_value(reg, entity, index, effective);
        value.effective = status ? effective : value.value;
        info.attributes.push_back(std::move(value));
      }
      for (const auto& status : statuses.entries)
        info.statuses.push_back(BattleStatusValue{status.id, status.remaining});
      info.equipment = equipment.equipped;
      info.actions = loadout.actions;
      if (const auto* character = find_character(tag.character))
        info.tags = character->tags;
      result.push_back(std::move(info));
    }
    return result;
  }

  std::uint64_t round_value() const
  {
    entt::registry& reg = const_cast<Impl*>(this)->registry();
    const auto view = reg.view<BattleStateComponent>();
    for (auto entity : view)
      return static_cast<std::uint64_t>(std::max<std::int64_t>(0, view.get<BattleStateComponent>(entity).round));
    return 0;
  }
};
/// @endcond

/// @cond INTERNAL
BattleSession::BattleSession(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
BattleSession::~BattleSession() = default;
/// @endcond

core::Status BattleSession::create(std::shared_ptr<const content::ResolvedContent> resolved,
                                   const content::ContentId& provider_id, const content::ContentId& encounter_id,
                                   BattleOptions options, std::unique_ptr<BattleSession>& out)
{
  out.reset();
  if (resolved == nullptr)
    return validation_error("battle.invalid_content", "Resolved content is required");
  if (provider_id.family().value() != content::kBattleProfileFamily)
    return validation_error("battle.provider_missing", "Provider identity must use family battle.profile");
  const content::ContentDefinition* definition = resolved->find(provider_id);
  if (definition == nullptr)
    return validation_error("battle.provider_missing", "Battle provider profile was not found in resolved content");
  const auto* profile = std::get_if<content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return validation_error("battle.provider_missing", "Provider identity is not a battle profile definition");
  if (options.battle_id.empty() || options.battle_id.size() > 128)
    return validation_error("battle.invalid_content", "Battle identifier must be non-empty and bounded");
  if (options.seed == 0)
    options.seed = 1;
  if (core::Status status = content::validate_battle_profile(*profile, {}); !status)
    return validation_error("battle.invalid_content", status.diagnostics().empty()
                                                        ? "Battle profile is invalid"
                                                        : status.diagnostics().front().message);
  const content::BattleEncounterDefinition* encounter = nullptr;
  for (const auto& candidate : profile->encounters)
    if (candidate.id == encounter_id)
      encounter = &candidate;
  if (encounter == nullptr)
    return validation_error("battle.encounter_missing", "Encounter is not declared by the selected provider profile");
  if (encounter->participants.size() > options.limits.max_participants)
    return resource_error("battle.limit_exceeded", "Encounter participant count exceeds the configured limit");
  if (profile->attributes.size() > options.limits.max_attributes_per_participant)
    return resource_error("battle.limit_exceeded", "Attribute count exceeds the configured limit");
  for (const auto& character : profile->characters)
    if (character.actions.size() > options.limits.max_actions_per_participant)
      return resource_error("battle.limit_exceeded", "Action loadout exceeds the configured limit");

  auto session = std::unique_ptr<BattleSession>(new BattleSession(std::make_unique<Impl>()));
  Impl& impl = *session->impl_;
  impl.resolved = resolved;
  impl.profile = *profile;
  impl.encounter = *encounter;
  impl.provider_id = provider_id;
  impl.encounter_id = encounter_id;
  impl.options = options;
  impl.options.hook_limits.max_input_fields = std::max<std::size_t>(impl.options.hook_limits.max_input_fields, 512);

  std::unique_ptr<scripting::RuleRuntime> runtime;
  const core::Status runtime_status = scripting::RuleRuntime::create(
    *resolved, profile->script.target, options.script_sources, options.script_grants, options.hook_limits, runtime);
  if (!runtime_status)
    return runtime_status;
  for (const auto& binding : profile->hooks)
    if (!runtime->has_function(binding.function))
      return validation_error("battle.hook_function_missing",
                              "Hook '" + binding.hook + "' references missing function '" + binding.function + "'");
  impl.rules = std::move(runtime);

  Impl* raw = &impl;
  if (core::Status status =
        impl.simulation.register_system(sim::SimulationPhase::simulate, "battle-runtime",
                                        [raw](sim::SimulationContext& context) { return raw->run_tick(context); });
      !status)
    return status;
  if (core::Status status = impl.simulation.add_rng_stream("battle", options.seed); !status)
    return status;
  if (core::Status status = impl.simulation.initialize(resolved); !status)
    return status;
  if (core::Status status =
        impl.simulation.configure_trace(sim::TraceOptions{options.enable_trace, options.max_trace_events});
      !status)
    return status;
  impl.lifecycle = BattleLifecycle::active;
  if (core::Status status = impl.initialize_participants(); !status)
    return status;
  raw->trace_event("battle.start:" + provider_id.canonical() + ":" + encounter_id.canonical(),
                   static_cast<std::int64_t>(options.seed));
  raw->observe("battle.entry", encounter_id.canonical(), provider_id.canonical(),
               static_cast<std::int64_t>(options.seed));
  out = std::move(session);
  return core::Status::ok();
}

core::Status BattleSession::advance_tick()
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::active)
    return refused_error("battle.not_active", "Battle session is not active");
  return impl_->simulation.advance_tick();
}

core::Status BattleSession::submit_action(sim::EntityId actor, const content::ContentId& action,
                                          std::optional<sim::EntityId> target)
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::active)
    return refused_error("battle.not_active", "Battle session is not active");
  entt::entity actor_entity = entt::null;
  if (core::Status status = impl_->resolve_participant(actor, actor_entity); !status)
    return validation_error("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->registry();
  if (!reg.all_of<ParticipantTag>(actor_entity))
    return validation_error("battle.invalid_participant", "Handle does not identify a battle participant");
  const ParticipantTag& tag = reg.get<ParticipantTag>(actor_entity);
  if (!tag.alive)
    return validation_error("battle.invalid_participant", "Actor is defeated");
  if (tag.controller == content::BattleController::enemy)
    return refused_error("battle.invalid_decision", "Enemy-controlled participants use provider enemy decisions");
  if (impl_->prevented_by_status(reg, actor_entity))
    return refused_error("battle.action_not_eligible", "Active status prevents action submission");
  const auto& loadout = reg.get<LoadoutComponent>(actor_entity).actions;
  if (std::find(loadout.begin(), loadout.end(), action) == loadout.end())
    return validation_error("battle.invalid_action", "Action is not present in the actor loadout");
  const auto* action_def = impl_->find_action(action);
  if (action_def == nullptr)
    return validation_error("battle.invalid_action", "Action definition is missing");
  PendingActionComponent& pending = reg.get<PendingActionComponent>(actor_entity);
  if (pending.pending)
    return validation_error("battle.action_already_pending", "Actor already has a staged action");
  if (impl_->active_pending_actions >= impl_->options.limits.max_pending_actions)
    return resource_error("battle.limit_exceeded", "Pending action capacity is exhausted");

  std::optional<std::size_t> target_index;
  entt::entity target_entity = entt::null;
  if (target.has_value())
  {
    if (core::Status status = impl_->resolve_participant(*target, target_entity); !status)
      return validation_error("battle.invalid_target", "Target handle is invalid, foreign or stale");
    if (!reg.all_of<ParticipantTag>(target_entity))
      return validation_error("battle.invalid_target", "Handle does not identify a battle participant");
    if (core::Status status = impl_->validate_target_for_action(reg, actor_entity, target_entity, *action_def); !status)
      return status;
    target_index = reg.get<ParticipantTag>(target_entity).index;
  }
  if (core::Status status = impl_->check_cost(reg, actor_entity, *action_def); !status)
    return status;
  entt::entity validation_target = actor_entity;
  if (target_index.has_value())
    validation_target = target_entity;
  else if (action_def->target_mode == content::BattleTargetMode::enemy ||
           action_def->target_mode == content::BattleTargetMode::ally)
  {
    Impl::ResolvedTargets targets;
    if (core::Status status = impl_->select_targets(reg, actor_entity, *action_def, std::nullopt, targets); !status)
      return status;
    validation_target = targets.entities.front();
  }
  if (core::Status status = impl_->action_eligible_hook(reg, actor_entity, validation_target, *action_def); !status)
    return status;
  pending.pending = true;
  pending.action = action;
  pending.target = target_index;
  ++impl_->active_pending_actions;
  impl_->trace_event("battle.action_submit:" + tag.slot + ":" + action.canonical(),
                     target_index.has_value() ? static_cast<std::int64_t>(*target_index) : -1);
  impl_->observe("battle.action_submitted", tag.slot, action.canonical(),
                 target_index.has_value() ? static_cast<std::int64_t>(*target_index) : -1);
  return core::Status::ok();
}

core::Status BattleSession::cancel_action(sim::EntityId actor)
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::active)
    return refused_error("battle.not_active", "Battle session is not active");
  entt::entity actor_entity = entt::null;
  if (core::Status status = impl_->resolve_participant(actor, actor_entity); !status)
    return validation_error("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  if (!impl_->registry().all_of<ParticipantTag>(actor_entity))
    return validation_error("battle.invalid_participant", "Handle does not identify a battle participant");
  PendingActionComponent& pending = impl_->registry().get<PendingActionComponent>(actor_entity);
  if (!pending.pending)
    return validation_error("battle.no_pending_action", "Actor has no staged action");
  pending = PendingActionComponent{};
  if (impl_->active_pending_actions > 0)
    --impl_->active_pending_actions;
  impl_->trace_event("battle.action_cancel:" + impl_->registry().get<ParticipantTag>(actor_entity).slot, 0);
  return core::Status::ok();
}

core::Status BattleSession::request_move(sim::EntityId actor, std::int64_t dx, std::int64_t dy)
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::active)
    return refused_error("battle.not_active", "Battle session is not active");
  if (dx < -1024 || dx > 1024 || dy < -1024 || dy > 1024)
    return validation_error("battle.invalid_movement", "Requested movement delta is outside the bounded plane");
  entt::entity actor_entity = entt::null;
  if (core::Status status = impl_->resolve_participant(actor, actor_entity); !status)
    return validation_error("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->registry();
  if (!reg.all_of<ParticipantTag>(actor_entity) || !reg.get<ParticipantTag>(actor_entity).alive)
    return validation_error("battle.invalid_participant", "Actor is not a living battle participant");
  std::int64_t adjusted_dx = dx;
  std::int64_t adjusted_dy = dy;
  if (core::Status status = impl_->movement_hook(reg, actor_entity, nullptr, adjusted_dx, adjusted_dy); !status)
    return status;
  return impl_->apply_position(reg, actor_entity, adjusted_dx, adjusted_dy);
}

core::Status BattleSession::equip(sim::EntityId actor, const content::ContentId& equipment)
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::active)
    return refused_error("battle.not_active", "Battle session is not active");
  entt::entity actor_entity = entt::null;
  if (core::Status status = impl_->resolve_participant(actor, actor_entity); !status)
    return validation_error("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->registry();
  if (!reg.all_of<ParticipantTag>(actor_entity) || !reg.get<ParticipantTag>(actor_entity).alive)
    return validation_error("battle.invalid_participant", "Actor is not a living battle participant");
  const auto* equipment_def = impl_->find_equipment(equipment);
  if (equipment_def == nullptr)
    return validation_error("battle.unknown_equipment", "Equipment definition is not declared by the provider");
  const ParticipantTag& tag = reg.get<ParticipantTag>(actor_entity);
  const auto* character = impl_->find_character(tag.character);
  if (character == nullptr || std::find(character->equipment_slots.begin(), character->equipment_slots.end(),
                                        equipment_def->slot) == character->equipment_slots.end())
    return validation_error("battle.ineligible_equipment", "Character does not accept the equipment slot");
  EquipmentBag saved = reg.get<EquipmentBag>(actor_entity);
  EquipmentBag& bag = reg.get<EquipmentBag>(actor_entity);
  for (auto& equipped : bag.equipped)
  {
    const auto* existing = impl_->find_equipment(equipped);
    if (existing != nullptr && existing->slot == equipment_def->slot)
    {
      equipped = equipment;
      std::sort(bag.equipped.begin(), bag.equipped.end(),
                [](const content::ContentId& first, const content::ContentId& second)
                { return first.canonical() < second.canonical(); });
      bool exists = false;
      for (std::size_t i = 0; i + 1u < bag.equipped.size(); ++i)
        if (bag.equipped[i] == bag.equipped[i + 1u])
          exists = true;
      if (exists)
        bag.equipped.erase(std::unique(bag.equipped.begin(), bag.equipped.end(),
                                       [](const content::ContentId& first, const content::ContentId& second)
                                       { return first == second; }),
                           bag.equipped.end());
      break;
    }
  }
  if (std::find(saved.equipped.begin(), saved.equipped.end(), equipment) == saved.equipped.end() &&
      std::none_of(bag.equipped.begin(), bag.equipped.end(),
                   [&](const content::ContentId& id) { return id == equipment; }))
  {
    const auto existing_slot = std::find_if(saved.equipped.begin(), saved.equipped.end(),
                                            [&](const content::ContentId& id)
                                            {
                                              const auto* existing = impl_->find_equipment(id);
                                              return existing != nullptr && existing->slot == equipment_def->slot;
                                            });
    if (existing_slot == saved.equipped.end())
      bag.equipped.push_back(equipment);
    std::sort(bag.equipped.begin(), bag.equipped.end(),
              [](const content::ContentId& first, const content::ContentId& second)
              { return first.canonical() < second.canonical(); });
  }
  const AttributeBag& attributes = reg.get<AttributeBag>(actor_entity);
  for (std::size_t index = 0; index < attributes.entries.size(); ++index)
  {
    std::int64_t value = 0;
    const core::Status status = impl_->effective_value(reg, actor_entity, index, value);
    if (!status)
    {
      reg.get<EquipmentBag>(actor_entity) = std::move(saved);
      return status;
    }
  }
  impl_->trace_event("battle.equip:" + tag.slot + ":" + equipment.canonical(), 0);
  impl_->observe("battle.equipment_changed", tag.slot, equipment.canonical(), 0);
  return core::Status::ok();
}

BattleLifecycle BattleSession::lifecycle() const noexcept
{
  return impl_ == nullptr ? BattleLifecycle::failed : impl_->lifecycle;
}
const std::optional<BattleOutcome>& BattleSession::outcome() const noexcept
{
  static const std::optional<BattleOutcome> none{};
  return impl_ == nullptr ? none : impl_->outcome;
}
const content::ContentId& BattleSession::provider_id() const noexcept
{
  static const content::ContentId empty{};
  return impl_ == nullptr ? empty : impl_->provider_id;
}
const content::ContentId& BattleSession::encounter_id() const noexcept
{
  static const content::ContentId empty{};
  return impl_ == nullptr ? empty : impl_->encounter_id;
}
std::uint32_t BattleSession::provider_version() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->profile.provider_version;
}
std::string_view BattleSession::provider_tag() const noexcept
{
  return impl_ == nullptr ? std::string_view{} : std::string_view(impl_->profile.provider_tag);
}
std::uint64_t BattleSession::tick() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->simulation.current_tick();
}
std::uint64_t BattleSession::round() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->round_value();
}
std::size_t BattleSession::participant_count() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->entity_order.size();
}
const std::vector<BattleObservation>& BattleSession::observations() const noexcept
{
  static const std::vector<BattleObservation> empty{};
  return impl_ == nullptr ? empty : impl_->observations;
}
scripting::RuleHookStats BattleSession::hook_stats() const
{
  return impl_ == nullptr || impl_->rules == nullptr ? scripting::RuleHookStats{} : impl_->rules->stats();
}
const sim::Simulation& BattleSession::simulation() const noexcept
{
  return impl_->simulation;
}
const content::BattleProfileDefinition& BattleSession::profile() const noexcept
{
  static const content::BattleProfileDefinition empty{};
  return impl_ == nullptr ? empty : impl_->profile;
}

std::vector<BattleParticipantInfo> BattleSession::participants() const
{
  if (impl_ == nullptr)
    return {};
  return const_cast<Impl*>(impl_.get())->build_participants();
}

std::optional<BattleParticipantInfo> BattleSession::participant(sim::EntityId handle) const
{
  if (impl_ == nullptr)
    return std::nullopt;
  entt::entity entity = entt::null;
  if (!impl_->resolve_participant(handle, entity))
    return std::nullopt;
  if (!impl_->registry().all_of<ParticipantTag>(entity))
    return std::nullopt;
  const std::vector<BattleParticipantInfo> all = participants();
  for (const auto& info : all)
    if (info.handle == handle)
      return info;
  return std::nullopt;
}

core::Status BattleSession::configure_trace(bool enabled, std::size_t max_events)
{
  if (impl_ == nullptr)
    return validation_error("battle.invalid_state", "Battle session is unavailable");
  return impl_->simulation.configure_trace(sim::TraceOptions{enabled, max_events});
}

std::string BattleSession::semantic_text() const
{
  std::string out;
  if (impl_ == nullptr)
    return out;
  Impl& impl = *const_cast<Impl*>(impl_.get());
  impl.emit_semantic(out);
  return out;
}

std::uint64_t BattleSession::semantic_fingerprint() const
{
  return core::fnv1a64(semantic_text());
}

core::Status apply_battle_outcome(const content::ResolvedContent& resolved, const BattleOutcome& outcome,
                                  BattleCampaignState& state)
{
  if (outcome.battle_token.empty() || outcome.provider.family().value() != content::kBattleProfileFamily)
    return validation_error("battle.invalid_outcome", "Battle outcome token or provider identity is invalid");
  if (std::find(state.applied_outcomes.begin(), state.applied_outcomes.end(), outcome.battle_token) !=
      state.applied_outcomes.end())
    return refused_error("battle.outcome_already_applied", "Battle outcome has already been applied");
  const content::ContentDefinition* definition = resolved.find(outcome.provider);
  if (definition == nullptr)
    return validation_error("battle.invalid_outcome", "Battle outcome references a missing provider profile");
  const auto* profile = std::get_if<content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return validation_error("battle.invalid_outcome", "Battle outcome provider is not a battle profile");
  const content::BattleEncounterDefinition* encounter = nullptr;
  for (const auto& candidate : profile->encounters)
    if (candidate.id == outcome.encounter)
      encounter = &candidate;
  if (encounter == nullptr)
    return validation_error("battle.invalid_outcome", "Battle outcome encounter is missing from the provider");
  const content::BattleAttributeDefinition* level_attribute = nullptr;
  for (const auto& attribute : profile->attributes)
    if (attribute.id == profile->progression_attribute)
      level_attribute = &attribute;
  if (level_attribute == nullptr)
    return validation_error("battle.invalid_outcome", "Provider progression attribute is missing");

  BattleCampaignState next = state;
  for (const BattleReward& reward : outcome.rewards)
  {
    if (reward.counter.expected_family.value() != content::kCampaignCounterFamily || reward.amount < 0)
      return validation_error("battle.invalid_outcome", "Reward reference or amount is invalid");
    const content::ContentDefinition* counter_def = resolved.find(reward.counter.target);
    const auto* counter =
      counter_def == nullptr ? nullptr : std::get_if<content::CampaignCounterDefinition>(counter_def);
    if (counter == nullptr)
      return validation_error("battle.invalid_outcome", "Reward references an unknown campaign counter");
    std::int64_t current = counter->initial_value;
    bool found = false;
    for (auto& [id, total] : next.counter_totals)
      if (id == reward.counter.target)
      {
        current = total;
        found = true;
        break;
      }
    std::int64_t updated = 0;
    if (!core::checked_add_i64(current, reward.amount, updated))
      return validation_error("battle.arithmetic_overflow", "Reward counter total overflows");
    if (updated < counter->minimum || updated > counter->maximum)
      return validation_error("battle.invalid_outcome", "Reward counter total exceeds authored bounds");
    if (found)
    {
      for (auto& [id, total] : next.counter_totals)
        if (id == reward.counter.target)
          total = updated;
    }
    else
      next.counter_totals.emplace_back(reward.counter.target, updated);
  }
  for (const BattleConsequence& consequence : outcome.consequences)
  {
    if (consequence.flag.expected_family.value() != content::kCampaignFlagFamily)
      return validation_error("battle.invalid_outcome", "Consequence reference is invalid");
    const content::ContentDefinition* flag_def = resolved.find(consequence.flag.target);
    const auto* flag = flag_def == nullptr ? nullptr : std::get_if<content::CampaignFlagDefinition>(flag_def);
    if (flag == nullptr)
      return validation_error("battle.invalid_outcome", "Consequence references an unknown campaign flag");
    bool found = false;
    for (auto& [id, value] : next.flag_values)
      if (id == consequence.flag.target)
      {
        value = consequence.value;
        found = true;
        break;
      }
    if (!found)
      next.flag_values.emplace_back(consequence.flag.target, consequence.value);
  }
  for (const BattleProgressionGrant& grant : outcome.progression)
  {
    if (!grant.character.valid() || grant.character.family().value() != content::kBattleCharacterFamily ||
        grant.experience < 0)
      return validation_error("battle.invalid_outcome", "Progression grant is invalid");
    auto entry = std::find_if(next.roster.begin(), next.roster.end(),
                              [&](const auto& candidate) { return candidate.character == grant.character; });
    if (entry == next.roster.end())
    {
      next.roster.push_back(BattleCampaignState::RosterEntry{grant.character, 0, 1, {}});
      entry = std::prev(next.roster.end());
    }
    std::int64_t experience = 0;
    if (!core::checked_add_i64(entry->experience, grant.experience, experience))
      return validation_error("battle.arithmetic_overflow", "Progression experience overflows");
    const std::int64_t old_levels = entry->experience / profile->progression_xp_per_level;
    const std::int64_t new_levels = experience / profile->progression_xp_per_level;
    std::int64_t level = 0;
    if (!core::checked_add_i64(entry->level, new_levels - old_levels, level))
      return validation_error("battle.arithmetic_overflow", "Progression level overflows");
    if (level < level_attribute->minimum || level > level_attribute->maximum)
      return validation_error("battle.invalid_outcome", "Progression level exceeds authored attribute bounds");
    entry->experience = experience;
    entry->level = level;
  }
  std::sort(next.roster.begin(), next.roster.end(), [](const auto& first, const auto& second)
            { return first.character.canonical() < second.character.canonical(); });
  std::sort(next.counter_totals.begin(), next.counter_totals.end(),
            [](const auto& first, const auto& second) { return first.first.canonical() < second.first.canonical(); });
  std::sort(next.flag_values.begin(), next.flag_values.end(),
            [](const auto& first, const auto& second) { return first.first.canonical() < second.first.canonical(); });
  next.applied_outcomes.push_back(outcome.battle_token);
  state = std::move(next);
  return core::Status::ok();
}

} // namespace ct::battle
