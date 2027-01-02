#include "../simulation/entity_store_access.hpp"

#include <ct/battle/battle_session.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/fixed_width.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>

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

namespace CT::Battle
{
namespace
{
Core::Status ValidationError(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::move(code), std::move(message));
}

Core::Status RefusedError(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Refused, std::move(code), std::move(message));
}

Core::Status ResourceError(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, std::move(code), std::move(message));
}

std::string LocalToken(const Content::ContentID& id)
{
  return id.LocalName().Value();
}

using Scripting::RuleHookInput;
using Scripting::RuleHookValue;
using Scripting::RuleHookValueKind;

struct ParticipantTag final
{
  std::size_t index{0};
  std::string slot{};
  Content::ContentID character{};
  std::string team{};
  Content::BattleController controller{Content::BattleController::Manual};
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
    Content::ContentID id{};
    std::int64_t base{0};
  };
  std::vector<Entry> entries{};
};

struct StatusBag final
{
  struct Entry final
  {
    Content::ContentID id{};
    std::int64_t remaining{0};
  };
  std::vector<Entry> entries{};
};

struct EquipmentBag final
{
  std::vector<Content::ContentID> equipped{};
};

struct LoadoutComponent final
{
  std::vector<Content::ContentID> actions{};
};

struct ReadinessComponent final
{
  std::int64_t readiness{0};
  bool acted{false};
};

struct PendingActionComponent final
{
  bool pending{false};
  Content::ContentID action{};
  std::optional<std::size_t> target{};
};

struct BattleStateComponent final
{
  std::int64_t round{0};
  bool roundOpen{false};
  bool failed{false};
  bool completed{false};
};

using ComponentRegistry = Sim::EntityStoreAccess;

template <typename Definition>
const Definition* FindDefinition(const std::vector<Definition>& definitions, const Content::ContentID& id) noexcept
{
  const auto iterator = std::find_if(definitions.begin(), definitions.end(),
                                     [&id](const Definition& definition) { return definition.id == id; });
  return iterator == definitions.end() ? nullptr : &*iterator;
}
} // namespace

const char* ToString(BattleLifecycle value) noexcept
{
  switch (value)
  {
    case BattleLifecycle::Active:
      return "active";
    case BattleLifecycle::Completed:
      return "completed";
    case BattleLifecycle::Failed:
      return "failed";
  }
  return "active";
}

/// @cond INTERNAL
struct BattleSession::Impl final
{
  std::shared_ptr<const Content::ResolvedContent> resolved{};
  Content::BattleProfileDefinition profile{};
  Content::BattleEncounterDefinition encounter{};
  Content::ContentID providerID{};
  Content::ContentID encounterID{};
  BattleOptions options{};
  Sim::Simulation simulation{};
  std::unique_ptr<Scripting::RuleRuntime> rules{};
  std::vector<Sim::EntityID> entityOrder{};
  Sim::EntityID controllerHandle{};
  std::vector<BattleObservation> observations{};
  std::optional<BattleOutcome> outcome{};
  BattleLifecycle lifecycle{BattleLifecycle::Active};
  std::uint64_t rngDraws{0};
  std::size_t hookCallsThisTick{0};
  std::size_t activePendingActions{0};

  // Lookup helpers over immutable profile content.
  const Content::BattleAttributeDefinition* FindAttribute(const Content::ContentID& id) const noexcept
  {
    return FindDefinition(profile.attributes, id);
  }
  const Content::BattleStatusDefinition* FindStatus(const Content::ContentID& id) const noexcept
  {
    return FindDefinition(profile.statuses, id);
  }
  const Content::BattleActionDefinition* FindAction(const Content::ContentID& id) const noexcept
  {
    return FindDefinition(profile.actions, id);
  }
  const Content::BattleEquipmentDefinition* FindEquipment(const Content::ContentID& id) const noexcept
  {
    return FindDefinition(profile.equipment, id);
  }
  const Content::BattleCharacterDefinition* FindCharacter(const Content::ContentID& id) const noexcept
  {
    return FindDefinition(profile.characters, id);
  }
  std::string HookFunction(std::string_view hook) const
  {
    for (const auto& binding : profile.hooks)
      if (binding.hook == hook)
        return binding.function;
    return {};
  }

  bool Tracing() const noexcept { return simulation.GetTraceOptions().enabled; }
  void Trace(Sim::TraceEventKind kind, std::string_view label, std::int64_t value = 0)
  {
    if (!Tracing())
      return;
    simulation.RecordTraceEvent(kind, label, value);
  }
  void Observe(std::string kind, std::string subject, std::string key, std::int64_t value)
  {
    observations.push_back(BattleObservation{std::move(kind), std::move(subject), std::move(key), value});
  }
  void TraceEvent(std::string label, std::int64_t value = 0)
  {
    if (!Tracing())
      return;
    simulation.RecordTraceEvent(Sim::TraceEventKind::Observation, label, value);
  }

  entt::registry& Registry() noexcept
  {
    return ComponentRegistry::Registry(Sim::SimulationAccess::Entities(simulation));
  }
  const entt::registry& Registry() const noexcept
  {
    return ComponentRegistry::Registry(Sim::SimulationAccess::Entities(const_cast<Sim::Simulation&>(simulation)));
  }

  Core::Status ResolveParticipant(Sim::EntityID handle, entt::entity& out) const
  {
    return ComponentRegistry::Resolve(Sim::SimulationAccess::Entities(const_cast<Sim::Simulation&>(simulation)), handle,
                                      out);
  }

  std::vector<entt::entity> SortedParticipants(entt::registry& reg) const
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

  const Content::BattleAttributeDefinition& AttributeDefinition(std::size_t index) const noexcept
  {
    return profile.attributes[index];
  }
  const AttributeBag::Entry* AttributeEntry(const AttributeBag& bag, const Content::ContentID& id) const noexcept
  {
    for (const auto& entry : bag.entries)
      if (entry.id == id)
        return &entry;
    return nullptr;
  }
  AttributeBag::Entry* AttributeEntry(AttributeBag& bag, const Content::ContentID& id) const noexcept
  {
    for (auto& entry : bag.entries)
      if (entry.id == id)
        return &entry;
    return nullptr;
  }

  Core::Status InvokeHook(std::string_view hook, const RuleHookInput& input, RuleHookValue& output)
  {
    if (hookCallsThisTick >= options.limits.maxHookCallsPerTick)
    {
      Trace(Sim::TraceEventKind::BudgetExhausted, "battle.hook_tick_limit", 0);
      return ResourceError("battle.hook_call_limit_exceeded", "Rule-hook calls per tick exceed the configured limit");
    }
    ++hookCallsThisTick;
    const std::string function = HookFunction(hook);
    if (function.empty())
      return ValidationError("battle.hook_missing", "Provider does not bind hook '" + std::string(hook) + "'");
    const Core::Status status = rules->Invoke(function, input, output);
    if (!status)
      return status;
    return Core::Status::Ok();
  }

  Core::Status AttributeFinalDelta(entt::registry& reg, entt::entity entity, const Content::ContentID& attributeID,
                                   std::int64_t baseValue, std::int64_t& deltaOut)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::FromInteger(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::FromString(tag.team)});
    input.push_back({"attribute", RuleHookValue::FromString(attributeID.Canonical())});
    input.push_back({"base", RuleHookValue::FromInteger(baseValue)});
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    for (std::size_t index = 0; index < bag.entries.size(); ++index)
    {
      const auto& entry = bag.entries[index];
      const auto& attribute = profile.attributes[index];
      std::int64_t equipmentBonus = 0;
      for (const Content::ContentID& equipped : reg.get<EquipmentBag>(entity).equipped)
      {
        const auto* equipment = FindEquipment(equipped);
        if (equipment == nullptr)
          continue;
        for (const auto& bonus : equipment->bonuses)
          if (bonus.attribute == entry.id)
          {
            std::int64_t sum = 0;
            if (!Core::CheckedAddI64(equipmentBonus, bonus.amount, sum))
              return ValidationError("battle.arithmetic_overflow", "Equipment bonus sum overflows");
            equipmentBonus = sum;
          }
      }
      std::int64_t statusBonus = 0;
      for (const auto& active : reg.get<StatusBag>(entity).entries)
      {
        const auto* statusDef = FindStatus(active.id);
        if (statusDef == nullptr)
          continue;
        for (const auto& modifier : statusDef->modifiers)
          if (modifier.attribute == entry.id)
          {
            std::int64_t sum = 0;
            if (!Core::CheckedAddI64(statusBonus, modifier.amount, sum))
              return ValidationError("battle.arithmetic_overflow", "Status modifier sum overflows");
            statusBonus = sum;
          }
      }
      std::int64_t effective = 0;
      if (!Core::CheckedAddI64(entry.base, equipmentBonus, effective) ||
          !Core::CheckedAddI64(effective, statusBonus, effective))
        return ValidationError("battle.arithmetic_overflow", "Effective attribute overflows");
      (void)attribute;
      input.push_back({"a_" + LocalToken(entry.id), RuleHookValue::FromInteger(effective)});
      input.push_back({"i_" + LocalToken(entry.id), RuleHookValue::FromInteger(static_cast<std::int64_t>(index))});
    }
    RuleHookValue result;
    if (Core::Status status = InvokeHook("attribute_final", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::Integer)
      return ValidationError("battle.invalid_hook_output", "attribute_final must return an integer");
    deltaOut = result.integer;
    return Core::Status::Ok();
  }

  Core::Status EffectiveValue(entt::registry& reg, entt::entity entity, std::size_t index, std::int64_t& out)
  {
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    if (index >= bag.entries.size())
      return ValidationError("battle.invalid_attribute", "Attribute index is out of range");
    const auto& entry = bag.entries[index];
    std::int64_t equipmentBonus = 0;
    for (const Content::ContentID& equipped : reg.get<EquipmentBag>(entity).equipped)
    {
      const auto* equipment = FindEquipment(equipped);
      if (equipment == nullptr)
        continue;
      for (const auto& bonus : equipment->bonuses)
        if (bonus.attribute == entry.id)
        {
          std::int64_t sum = 0;
          if (!Core::CheckedAddI64(equipmentBonus, bonus.amount, sum))
            return ValidationError("battle.arithmetic_overflow", "Equipment bonus overflows");
          equipmentBonus = sum;
        }
    }
    std::int64_t statusBonus = 0;
    for (const auto& active : reg.get<StatusBag>(entity).entries)
    {
      const auto* statusDef = FindStatus(active.id);
      if (statusDef == nullptr)
        continue;
      for (const auto& modifier : statusDef->modifiers)
        if (modifier.attribute == entry.id)
        {
          std::int64_t sum = 0;
          if (!Core::CheckedAddI64(statusBonus, modifier.amount, sum))
            return ValidationError("battle.arithmetic_overflow", "Status modifier overflows");
          statusBonus = sum;
        }
    }
    std::int64_t value = 0;
    if (!Core::CheckedAddI64(entry.base, equipmentBonus, value) || !Core::CheckedAddI64(value, statusBonus, value))
      return ValidationError("battle.arithmetic_overflow", "Effective attribute overflows");
    const auto& attribute = profile.attributes[index];
    std::int64_t delta = 0;
    if (Core::Status status = AttributeFinalDelta(reg, entity, entry.id, value, delta); !status)
      return status;
    if (!Core::CheckedAddI64(value, delta, value))
      return ValidationError("battle.arithmetic_overflow", "Final attribute value overflows");
    value = std::clamp(value, attribute.minimum, attribute.maximum);
    out = value;
    return Core::Status::Ok();
  }

  void AddAttributeFields(RuleHookInput& input, entt::registry& reg, entt::entity entity, std::string_view valuePrefix,
                          std::string_view indexPrefix, Core::Status& status)
  {
    if (!status)
      return;
    const AttributeBag& bag = reg.get<AttributeBag>(entity);
    for (std::size_t index = 0; index < bag.entries.size(); ++index)
    {
      std::int64_t value = 0;
      status = EffectiveValue(reg, entity, index, value);
      if (!status)
        return;
      const std::string token = LocalToken(bag.entries[index].id);
      input.push_back({std::string(valuePrefix) + token, RuleHookValue::FromInteger(value)});
      input.push_back({std::string(indexPrefix) + token, RuleHookValue::FromInteger(static_cast<std::int64_t>(index))});
    }
  }

  Core::Status ApplyAttributeDelta(entt::registry& reg, entt::entity entity, std::size_t index, std::int64_t delta)
  {
    AttributeBag& bag = reg.get<AttributeBag>(entity);
    if (index >= bag.entries.size())
      return ValidationError("battle.invalid_hook_output", "Hook attribute delta index is out of range");
    const auto& definition = profile.attributes[index];
    std::int64_t sum = 0;
    if (!Core::CheckedAddI64(bag.entries[index].base, delta, sum))
      return ValidationError("battle.arithmetic_overflow", "Attribute adjustment overflows signed 64-bit range");
    bag.entries[index].base = std::clamp(sum, definition.minimum, definition.maximum);
    Observe("battle.resource_changed", reg.get<ParticipantTag>(entity).slot, definition.id.Canonical(), delta);
    return Core::Status::Ok();
  }

  Core::Status ApplyFlatDeltas(entt::registry& reg, entt::entity entity, const std::vector<std::int64_t>& flat,
                               std::size_t maxPairs)
  {
    if (flat.size() % 2u != 0 || flat.size() / 2u > maxPairs)
      return ValidationError("battle.invalid_hook_output",
                             "Hook delta output must be flat [attribute-index, delta] pairs within the limit");
    for (std::size_t offset = 0; offset < flat.size(); offset += 2u)
    {
      const std::int64_t index = flat[offset];
      if (index < 0 || static_cast<std::size_t>(index) >= profile.attributes.size())
        return ValidationError("battle.invalid_hook_output", "Hook attribute index is out of range");
      if (Core::Status status = ApplyAttributeDelta(reg, entity, static_cast<std::size_t>(index), flat[offset + 1u]);
          !status)
        return status;
    }
    return Core::Status::Ok();
  }

  Core::Status ValidateFlatDeltas(const std::vector<std::int64_t>& flat, std::size_t maxPairs) const
  {
    if (flat.size() % 2u != 0 || flat.size() / 2u > maxPairs)
      return ValidationError("battle.invalid_hook_output",
                             "Hook delta output must be flat [attribute-index, delta] pairs within the limit");
    for (std::size_t offset = 0; offset < flat.size(); offset += 2u)
      if (flat[offset] < 0 || static_cast<std::size_t>(flat[offset]) >= profile.attributes.size())
        return ValidationError("battle.invalid_hook_output", "Hook attribute index is out of range");
    return Core::Status::Ok();
  }

  Core::Status CheckCost(entt::registry& reg, entt::entity actor, const Content::BattleActionDefinition& action)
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
        return ValidationError("battle.invalid_content", "Action cost references a missing attribute");
      std::int64_t value = 0;
      if (Core::Status status = EffectiveValue(reg, actor, index, value); !status)
        return status;
      if (value < cost.amount)
        return ValidationError("battle.insufficient_resource",
                               "Actor '" + reg.get<ParticipantTag>(actor).slot + "' lacks resource for cost");
    }
    return Core::Status::Ok();
  }

  bool HasStatus(const entt::registry& reg, entt::entity entity, std::string_view statusToken) const
  {
    for (const auto& active : reg.get<StatusBag>(entity).entries)
      if (LocalToken(active.id) == statusToken)
        return true;
    return false;
  }

  bool PreventedByStatus(const entt::registry& reg, entt::entity entity) const
  {
    for (const auto& active : reg.get<StatusBag>(entity).entries)
    {
      const auto* definition = FindStatus(active.id);
      if (definition != nullptr && definition->preventsAction)
        return true;
    }
    return false;
  }

  Core::Status ActionEligibleHook(entt::registry& reg, entt::entity actor, entt::entity target,
                                  const Content::BattleActionDefinition& action)
  {
    const ParticipantTag& actorTag = reg.get<ParticipantTag>(actor);
    const ParticipantTag& targetTag = reg.get<ParticipantTag>(target);
    RuleHookInput input;
    input.push_back({"actor", RuleHookValue::FromInteger(static_cast<std::int64_t>(actorTag.index))});
    input.push_back({"team", RuleHookValue::FromString(actorTag.team)});
    input.push_back({"target", RuleHookValue::FromInteger(static_cast<std::int64_t>(targetTag.index))});
    input.push_back({"target_team", RuleHookValue::FromString(targetTag.team)});
    input.push_back({"action", RuleHookValue::FromString(action.id.Canonical())});
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    Core::Status status = Core::Status::Ok();
    AddAttributeFields(input, reg, actor, "a_", "i_", status);
    if (!status)
      return status;
    RuleHookValue result;
    if (Core::Status hookStatus = InvokeHook("action_eligible", input, result); !hookStatus)
      return hookStatus;
    if (result.kind == RuleHookValueKind::Boolean)
      return result.boolean ? Core::Status::Ok()
                            : RefusedError("battle.action_not_eligible", "Provider hook rejected action eligibility");
    if (result.kind == RuleHookValueKind::Integer && (result.integer == 0 || result.integer == 1))
      return result.integer == 1
               ? Core::Status::Ok()
               : RefusedError("battle.action_not_eligible", "Provider hook rejected action eligibility");
    return ValidationError("battle.invalid_hook_output", "action_eligible must return a boolean");
  }

  bool TargetAffiliationOk(const ParticipantTag& actor, const ParticipantTag& target,
                           Content::BattleTargetMode mode) const noexcept
  {
    if (mode == Content::BattleTargetMode::Enemy || mode == Content::BattleTargetMode::AllEnemies)
      return target.alive && actor.team != target.team;
    return target.alive && actor.team == target.team;
  }

  Core::Status ValidateTargetForAction(entt::registry& reg, entt::entity actor, entt::entity target,
                                       const Content::BattleActionDefinition& action)
  {
    const ParticipantTag& actorTag = reg.get<ParticipantTag>(actor);
    const ParticipantTag& targetTag = reg.get<ParticipantTag>(target);
    if (!targetTag.alive)
      return ValidationError("battle.invalid_target", "Target participant is not alive");
    if (action.targetMode == Content::BattleTargetMode::Self)
    {
      if (target != actor)
        return ValidationError("battle.invalid_target", "Self-target action requires the actor as target");
      return Core::Status::Ok();
    }
    if (action.targetMode == Content::BattleTargetMode::AllEnemies)
      return ValidationError("battle.invalid_target", "Multi-target action does not accept one explicit target");
    if (!TargetAffiliationOk(actorTag, targetTag, action.targetMode))
      return ValidationError("battle.invalid_target", "Target affiliation is not eligible for this action");
    return Core::Status::Ok();
  }

  struct ResolvedTargets final
  {
    std::vector<entt::entity> entities{};
  };

  Core::Status SelectTargets(entt::registry& reg, entt::entity actor, const Content::BattleActionDefinition& action,
                             std::optional<std::size_t> explicitTarget, ResolvedTargets& out)
  {
    const ParticipantTag& actorTag = reg.get<ParticipantTag>(actor);
    std::vector<entt::entity> all = SortedParticipants(reg);
    if (action.targetMode == Content::BattleTargetMode::Self)
    {
      out.entities = {actor};
      return Core::Status::Ok();
    }
    if (action.targetMode == Content::BattleTargetMode::AllEnemies)
    {
      for (entt::entity candidate : all)
        if (reg.get<ParticipantTag>(candidate).alive && reg.get<ParticipantTag>(candidate).team != actorTag.team)
          out.entities.push_back(candidate);
      if (out.entities.empty())
        return ValidationError("battle.no_valid_target", "No living opposing target is available");
      return Core::Status::Ok();
    }
    if (explicitTarget.has_value())
    {
      for (entt::entity candidate : all)
        if (reg.get<ParticipantTag>(candidate).index == *explicitTarget)
        {
          if (Core::Status status = ValidateTargetForAction(reg, actor, candidate, action); !status)
            return status;
          out.entities = {candidate};
          return Core::Status::Ok();
        }
      return ValidationError("battle.invalid_target", "Explicit target participant is missing");
    }
    std::vector<std::int64_t> candidates;
    std::vector<entt::entity> candidateEntities;
    for (entt::entity candidate : all)
    {
      const ParticipantTag& tag = reg.get<ParticipantTag>(candidate);
      if (candidate != actor && TargetAffiliationOk(actorTag, tag, action.targetMode))
      {
        candidates.push_back(static_cast<std::int64_t>(tag.index));
        candidateEntities.push_back(candidate);
      }
    }
    if (action.targetMode == Content::BattleTargetMode::Ally && actorTag.alive)
    {
      candidates.push_back(static_cast<std::int64_t>(actorTag.index));
      candidateEntities.push_back(actor);
    }
    if (candidates.empty())
      return ValidationError("battle.no_valid_target", "No eligible target is available");
    RuleHookInput input;
    input.push_back({"actor", RuleHookValue::FromInteger(static_cast<std::int64_t>(actorTag.index))});
    input.push_back({"team", RuleHookValue::FromString(actorTag.team)});
    input.push_back({"action", RuleHookValue::FromString(action.id.Canonical())});
    input.push_back({"mode", RuleHookValue::FromString(Content::ToString(action.targetMode))});
    input.push_back({"candidates", RuleHookValue::FromIntegers(candidates)});
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    RuleHookValue result;
    if (Core::Status status = InvokeHook("select_targets", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::Integers || result.integers.size() != 1u)
      return ValidationError("battle.invalid_hook_output", "select_targets must return one target index");
    const std::int64_t selected = result.integers[0];
    for (std::size_t index = 0; index < candidates.size(); ++index)
      if (candidates[index] == selected)
      {
        out.entities = {candidateEntities[index]};
        return Core::Status::Ok();
      }
    return ValidationError("battle.invalid_hook_output", "select_targets returned an ineligible participant index");
  }

  Core::Status ApplyCosts(entt::registry& reg, entt::entity actor, const Content::BattleActionDefinition& action)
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
        return ValidationError("battle.invalid_content", "Action cost references an unknown attribute");
      deduced.emplace_back(index, cost.amount);
    }
    // Validate all arithmetic before any mutation.
    std::vector<AttributeBag::Entry> copy = bag.entries;
    for (const auto& [index, amount] : deduced)
    {
      std::int64_t next = 0;
      if (!Core::CheckedAddI64(copy[index].base, -amount, next))
        return ValidationError("battle.arithmetic_overflow", "Action cost underflows signed 64-bit range");
      copy[index].base = std::clamp(next, profile.attributes[index].minimum, profile.attributes[index].maximum);
    }
    AttributeBag& mutableBag = reg.get<AttributeBag>(actor);
    mutableBag.entries = std::move(copy);
    for (const auto& [index, amount] : deduced)
      Observe("battle.resource_changed", reg.get<ParticipantTag>(actor).slot, profile.attributes[index].id.Canonical(),
              -amount);
    return Core::Status::Ok();
  }

  Core::Status ApplyStatus(entt::registry& reg, entt::entity target, const Content::ContentID& statusID,
                           std::int64_t turns, const std::string& sourceSlot)
  {
    const auto* definition = FindStatus(statusID);
    if (definition == nullptr)
      return ValidationError("battle.invalid_content", "Applied status definition is missing");
    const std::int64_t duration = turns > 0 ? turns : definition->duration;
    StatusBag& bag = reg.get<StatusBag>(target);
    const ParticipantTag& tag = reg.get<ParticipantTag>(target);
    for (auto& active : bag.entries)
    {
      if (active.id != statusID)
        continue;
      if (definition->stacking == Content::BattleStacking::Stack)
      {
        if (bag.entries.size() >= options.limits.maxStatusesPerParticipant)
          return ResourceError("battle.limit_exceeded", "Participant status capacity is exhausted");
        bag.entries.push_back(StatusBag::Entry{statusID, duration});
      }
      else if (definition->stacking == Content::BattleStacking::Replace)
      {
        active.remaining = duration;
      }
      else
      {
        std::int64_t sum = 0;
        if (!Core::CheckedAddI64(active.remaining, duration, sum))
          return ValidationError("battle.arithmetic_overflow", "Status duration refresh overflows");
        active.remaining = sum;
      }
      TraceEvent("battle.status_apply:" + tag.slot + ":" + statusID.Canonical(), duration);
      Observe("battle.status_changed", tag.slot, statusID.Canonical(), duration);
      return Core::Status::Ok();
    }
    if (bag.entries.size() >= options.limits.maxStatusesPerParticipant)
      return ResourceError("battle.limit_exceeded", "Participant status capacity is exhausted");
    bag.entries.push_back(StatusBag::Entry{statusID, duration});
    TraceEvent("battle.status_apply:" + tag.slot + ":" + statusID.Canonical(), duration);
    Observe("battle.status_changed", tag.slot, statusID.Canonical(), duration);
    (void)sourceSlot;
    return Core::Status::Ok();
  }

  Core::Status CheckDefeats(entt::registry& reg)
  {
    for (entt::entity entity : SortedParticipants(reg))
    {
      ParticipantTag& tag = reg.get<ParticipantTag>(entity);
      if (!tag.alive)
        continue;
      const AttributeBag& bag = reg.get<AttributeBag>(entity);
      bool defeated = false;
      for (std::size_t index = 0; index < bag.entries.size(); ++index)
      {
        if (!profile.attributes[index].defeatAtMinimum)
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
        if (activePendingActions > 0)
          --activePendingActions;
      }
      reg.get<StatusBag>(entity).entries.clear();
      TraceEvent("battle.defeat:" + tag.slot, static_cast<std::int64_t>(tag.index));
      Observe("battle.defeated", tag.slot, {}, static_cast<std::int64_t>(tag.index));
    }
    return Core::Status::Ok();
  }

  Core::Status MovementHook(entt::registry& reg, entt::entity actor, const Content::BattleActionDefinition* action,
                            std::int64_t& dx, std::int64_t& dy)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(actor);
    const PositionComponent& position = reg.get<PositionComponent>(actor);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::FromInteger(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::FromString(tag.team)});
    input.push_back({"x", RuleHookValue::FromInteger(position.x)});
    input.push_back({"y", RuleHookValue::FromInteger(position.y)});
    input.push_back({"dx", RuleHookValue::FromInteger(dx)});
    input.push_back({"dy", RuleHookValue::FromInteger(dy)});
    input.push_back({"action", RuleHookValue::FromString(action == nullptr ? "none" : action->id.Canonical())});
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    RuleHookValue result;
    if (Core::Status status = InvokeHook("movement_policy", input, result); !status)
      return status;
    if (result.kind != RuleHookValueKind::Integers)
      return ValidationError("battle.invalid_hook_output", "movement_policy must return an integer list");
    if (result.integers.empty())
      return RefusedError("battle.movement_refused", "Provider movement hook refused the movement");
    if (result.integers.size() != 2u)
      return ValidationError("battle.invalid_hook_output", "movement_policy must return [dx, dy] or []");
    dx = result.integers[0];
    dy = result.integers[1];
    return Core::Status::Ok();
  }

  Core::Status ApplyPosition(entt::registry& reg, entt::entity actor, std::int64_t dx, std::int64_t dy)
  {
    PositionComponent& position = reg.get<PositionComponent>(actor);
    std::int64_t nextX = 0;
    std::int64_t nextY = 0;
    if (!Core::CheckedAddI64(position.x, dx, nextX) || !Core::CheckedAddI64(position.y, dy, nextY))
      return ValidationError("battle.arithmetic_overflow", "Movement position overflows");
    if (nextX < -1024 || nextX > 1024 || nextY < -1024 || nextY > 1024)
      return ValidationError("battle.invalid_movement", "Movement leaves the bounded logical battle plane");
    position.x = nextX;
    position.y = nextY;
    const ParticipantTag& tag = reg.get<ParticipantTag>(actor);
    TraceEvent("battle.move:" + tag.slot, nextX);
    Observe("battle.moved", tag.slot, {}, nextX * 4096 + nextY);
    return Core::Status::Ok();
  }

  Core::Status InitializeParticipants()
  {
    entt::registry& reg = Registry();
    Sim::EntityID root;
    if (Core::Status status = simulation.CreateEntity(root); !status)
      return status;
    controllerHandle = root;
    entt::entity rootEntity = entt::null;
    if (Core::Status status = ResolveParticipant(root, rootEntity); !status)
      return status;
    reg.emplace<BattleStateComponent>(rootEntity, BattleStateComponent{0, false, false, false});
    std::size_t partyMembers = 0;
    for (const auto& declaration : encounter.participants)
      if (declaration.team == profile.playerTeam)
        ++partyMembers;
    if (partyMembers > profile.partyMaxActive)
      return ValidationError("battle.party_limit_exceeded",
                             "Encounter party members exceed the authored active-party limit");

    for (std::size_t index = 0; index < encounter.participants.size(); ++index)
    {
      const auto& declaration = encounter.participants[index];
      const auto* character = FindCharacter(declaration.character);
      if (character == nullptr)
        return ValidationError("battle.invalid_content", "Encounter participant character is missing");
      Sim::EntityID handle;
      if (Core::Status status = simulation.CreateEntity(handle); !status)
        return status;
      entt::entity entity = entt::null;
      if (Core::Status status = ResolveParticipant(handle, entity); !status)
        return status;
      entityOrder.push_back(handle);
      reg.emplace<ParticipantTag>(entity, ParticipantTag{index, declaration.slot, declaration.character,
                                                         declaration.team, declaration.controller, true});
      reg.emplace<PositionComponent>(entity, PositionComponent{declaration.x, declaration.y});
      AttributeBag attributes;
      for (const auto& attribute : profile.attributes)
        attributes.entries.push_back(AttributeBag::Entry{attribute.id, attribute.initial});
      for (const auto& delta : character->attributes)
      {
        auto* entry = AttributeEntry(attributes, delta.attribute);
        if (entry == nullptr)
          return ValidationError("battle.invalid_content", "Character attribute is missing from profile");
        const auto* definition = FindAttribute(delta.attribute);
        if (delta.amount < definition->minimum || delta.amount > definition->maximum)
          return ValidationError("battle.invalid_content", "Character attribute value is outside declared bounds");
        entry->base = delta.amount;
      }
      reg.emplace<AttributeBag>(entity, std::move(attributes));
      reg.emplace<StatusBag>(entity);
      EquipmentBag equipment;
      equipment.equipped = declaration.equipment.empty() ? character->equipment : declaration.equipment;
      std::sort(equipment.equipped.begin(), equipment.equipped.end(),
                [](const Content::ContentID& first, const Content::ContentID& second)
                { return first.Canonical() < second.Canonical(); });
      reg.emplace<EquipmentBag>(entity, std::move(equipment));
      reg.emplace<LoadoutComponent>(entity, LoadoutComponent{character->actions});
      reg.emplace<ReadinessComponent>(entity, ReadinessComponent{profile.initialReadiness, false});
      reg.emplace<PendingActionComponent>(entity);

      RuleHookInput input;
      input.push_back({"participant", RuleHookValue::FromInteger(static_cast<std::int64_t>(index))});
      input.push_back({"team", RuleHookValue::FromString(declaration.team)});
      input.push_back({"character", RuleHookValue::FromString(declaration.character.Canonical())});
      input.push_back({"tick", RuleHookValue::FromInteger(0)});
      Core::Status status = Core::Status::Ok();
      AddAttributeFields(input, reg, entity, "a_", "i_", status);
      if (!status)
        return status;
      RuleHookValue result;
      if (Core::Status hook = InvokeHook("initialize", input, result); !hook)
        return hook;
      if (result.kind != RuleHookValueKind::Integer)
        return ValidationError("battle.invalid_hook_output", "initialize must return an integer readiness adjustment");
      std::int64_t readiness = 0;
      if (!Core::CheckedAddI64(reg.get<ReadinessComponent>(entity).readiness, result.integer, readiness) ||
          readiness < 0)
        return ValidationError("battle.arithmetic_overflow", "Initialize readiness adjustment is invalid");
      reg.get<ReadinessComponent>(entity).readiness = readiness;
      TraceEvent("battle.participant:" + declaration.slot, static_cast<std::int64_t>(index));
      Observe("battle.participant", declaration.slot, declaration.team, static_cast<std::int64_t>(index));
    }
    return Core::Status::Ok();
  }

  Core::Status CallScheduleGain(entt::registry& reg, entt::entity entity, std::int64_t& gain)
  {
    const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
    RuleHookInput input;
    input.push_back({"participant", RuleHookValue::FromInteger(static_cast<std::int64_t>(tag.index))});
    input.push_back({"team", RuleHookValue::FromString(tag.team)});
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    input.push_back({"round", RuleHookValue::FromInteger(reg.get<BattleStateComponent>(ControllerEntity()).round)});
    Core::Status status = Core::Status::Ok();
    AddAttributeFields(input, reg, entity, "a_", "i_", status);
    if (!status)
      return status;
    RuleHookValue result;
    if (Core::Status hook = InvokeHook("schedule_gain", input, result); !hook)
      return hook;
    if (result.kind != RuleHookValueKind::Integer || result.integer <= 0)
      return ValidationError("battle.invalid_hook_output", "schedule_gain must return a positive integer");
    gain = result.integer;
    return Core::Status::Ok();
  }

  entt::entity ControllerEntity() const
  {
    entt::entity entity = entt::null;
    (void)ResolveParticipant(controllerHandle, entity);
    return entity;
  }

  Core::Status ValidateDecision(entt::registry& reg, entt::entity actor, const std::vector<std::int64_t>& choice,
                                const Content::BattleActionDefinition*& actionOut,
                                std::optional<std::size_t>& targetOut)
  {
    if (choice.size() != 2u)
      return ValidationError("battle.invalid_enemy_decision",
                             "enemy_decision must return [action-index, target-index]");
    const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
    if (choice[0] < 0 || static_cast<std::size_t>(choice[0]) >= loadout.size())
      return ValidationError("battle.invalid_enemy_decision", "enemy_decision selected an invalid action index");
    const auto* action = FindAction(loadout[static_cast<std::size_t>(choice[0])]);
    if (action == nullptr)
      return ValidationError("battle.invalid_enemy_decision", "Selected action definition is missing");
    if (choice[1] < -1 || choice[1] > static_cast<std::int64_t>(entityOrder.size() - 1u))
      return ValidationError("battle.invalid_enemy_decision", "enemy_decision selected an invalid target index");
    if (action->targetMode == Content::BattleTargetMode::Enemy || action->targetMode == Content::BattleTargetMode::Ally)
    {
      if (choice[1] < 0)
        return ValidationError("battle.invalid_enemy_decision", "Selected action requires an explicit target");
      targetOut = static_cast<std::size_t>(choice[1]);
    }
    else
    {
      targetOut.reset();
    }
    actionOut = action;
    return Core::Status::Ok();
  }

  Core::Status CompleteOutcome(entt::registry& reg, const std::string& token)
  {
    const Content::BattleOutcomeDefinition* outcomeDef = nullptr;
    for (const auto& candidate : profile.outcomes)
      if (candidate.token == token)
        outcomeDef = &candidate;
    if (outcomeDef == nullptr)
      return ValidationError("battle.invalid_outcome", "Provider returned an undeclared outcome token '" + token + "'");
    BattleOutcome result;
    result.provider = providerID;
    result.encounter = encounterID;
    result.outcome = token;
    result.success = outcomeDef->success;
    result.battleToken =
      std::string("bt-") + std::to_string(options.seed) + "-" +
      Core::HexU64(Core::FNV1a64(providerID.Canonical() + "|" + encounterID.Canonical() + "|" + options.battleID + "|" +
                                 std::to_string(options.seed) + "|" + token),
                   false);

    std::vector<std::int64_t> rewardBases;
    for (const auto& reward : encounter.rewards)
      rewardBases.push_back(reward.base);
    auto appendTeamFields = [&](RuleHookInput& input)
    {
      std::set<std::string> teams;
      for (entt::entity entity : SortedParticipants(reg))
        teams.insert(reg.get<ParticipantTag>(entity).team);
      for (const std::string& team : teams)
      {
        std::int64_t alive = 0;
        for (entt::entity entity : SortedParticipants(reg))
        {
          const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
          if (tag.team == team && tag.alive)
            ++alive;
        }
        input.push_back({"alive_" + team, RuleHookValue::FromInteger(alive)});
      }
      input.push_back({"team_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(teams.size()))});
    };

    if (!encounter.rewards.empty())
    {
      RuleHookInput input;
      input.push_back({"outcome", RuleHookValue::FromString(token)});
      input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
      input.push_back({"round", RuleHookValue::FromInteger(reg.get<BattleStateComponent>(ControllerEntity()).round)});
      input.push_back(
        {"reward_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(encounter.rewards.size()))});
      appendTeamFields(input);
      for (std::size_t index = 0; index < encounter.rewards.size(); ++index)
        input.push_back(
          {"reward_" + encounter.rewards[index].token, RuleHookValue::FromInteger(encounter.rewards[index].base)});
      RuleHookValue values;
      if (Core::Status status = InvokeHook("reward_calculate", input, values); !status)
        return status;
      if (values.kind != RuleHookValueKind::Integers || values.integers.size() != encounter.rewards.size())
        return ValidationError("battle.invalid_hook_output",
                               "reward_calculate must return one integer per encounter reward");
      for (std::size_t index = 0; index < encounter.rewards.size(); ++index)
      {
        if (values.integers[index] < 0)
          return ValidationError("battle.invalid_hook_output", "Reward amount must be nonnegative");
        BattleReward reward;
        reward.token = encounter.rewards[index].token;
        reward.counter = encounter.rewards[index].counter;
        reward.amount = values.integers[index];
        TraceEvent("battle.reward:" + reward.token, reward.amount);
        Observe("battle.reward", reward.token, reward.counter.target.Canonical(), reward.amount);
        result.rewards.push_back(std::move(reward));
      }
    }

    if (!encounter.consequences.empty())
    {
      RuleHookInput input;
      input.push_back({"outcome", RuleHookValue::FromString(token)});
      input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
      input.push_back({"round", RuleHookValue::FromInteger(reg.get<BattleStateComponent>(ControllerEntity()).round)});
      input.push_back(
        {"consequence_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(encounter.consequences.size()))});
      appendTeamFields(input);
      for (const auto& reward : result.rewards)
        input.push_back({"reward_" + reward.token, RuleHookValue::FromInteger(reward.amount)});
      RuleHookValue flags;
      if (Core::Status status = InvokeHook("campaign_consequence", input, flags); !status)
        return status;
      if (flags.kind != RuleHookValueKind::Integers || flags.integers.size() != encounter.consequences.size())
        return ValidationError("battle.invalid_hook_output",
                               "campaign_consequence must return one 0/1 value per consequence");
      for (std::size_t index = 0; index < encounter.consequences.size(); ++index)
      {
        if (flags.integers[index] != 0 && flags.integers[index] != 1)
          return ValidationError("battle.invalid_hook_output", "Consequence selection must be 0 or 1");
        if (flags.integers[index] == 1)
        {
          BattleConsequence consequence;
          consequence.token = encounter.consequences[index].token;
          consequence.flag = encounter.consequences[index].flag;
          consequence.value = encounter.consequences[index].value;
          TraceEvent("battle.consequence:" + consequence.token, consequence.value ? 1 : 0);
          Observe("battle.consequence", consequence.token, consequence.flag.target.Canonical(),
                  consequence.value ? 1 : 0);
          result.consequences.push_back(std::move(consequence));
        }
      }
    }

    std::int64_t progressionXp = 0;
    for (std::size_t index = 0; index < result.rewards.size(); ++index)
      if (encounter.rewards[index].progression)
      {
        std::int64_t sum = 0;
        if (!Core::CheckedAddI64(progressionXp, result.rewards[index].amount, sum))
          return ValidationError("battle.arithmetic_overflow", "Progression experience sum overflows");
        progressionXp = sum;
      }
    if (progressionXp > 0)
    {
      std::set<Content::ContentID> granted;
      for (entt::entity entity : SortedParticipants(reg))
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (tag.alive && tag.team == profile.playerTeam && granted.insert(tag.character).second)
          result.progression.push_back(BattleProgressionGrant{tag.character, progressionXp});
      }
    }

    for (entt::entity entity : SortedParticipants(reg))
    {
      PendingActionComponent& pending = reg.get<PendingActionComponent>(entity);
      if (pending.pending)
      {
        pending = PendingActionComponent{};
        TraceEvent("battle.pending_invalidated:" + reg.get<ParticipantTag>(entity).slot, 1);
      }
    }
    activePendingActions = 0;
    BattleStateComponent& state = reg.get<BattleStateComponent>(ControllerEntity());
    state.completed = true;
    lifecycle = BattleLifecycle::Completed;
    outcome = std::move(result);
    TraceEvent("battle.completed:" + token, outcome->success ? 1 : 0);
    Observe("battle.completed", token, {}, outcome->success ? 1 : 0);
    return Core::Status::Ok();
  }

  Core::Status ProcessStatuses(entt::registry& reg)
  {
    for (entt::entity entity : SortedParticipants(reg))
    {
      ParticipantTag& tag = reg.get<ParticipantTag>(entity);
      if (!tag.alive)
        continue;
      StatusBag& bag = reg.get<StatusBag>(entity);
      for (std::size_t index = 0; index < bag.entries.size();)
      {
        const Content::ContentID statusID = bag.entries[index].id;
        const std::int64_t initialRemaining = bag.entries[index].remaining;
        const Content::BattleStatusDefinition* definition = FindStatus(statusID);
        if (definition == nullptr)
          return ValidationError("battle.invalid_content", "Active status definition is missing");
        RuleHookInput input;
        input.push_back({"participant", RuleHookValue::FromInteger(static_cast<std::int64_t>(tag.index))});
        input.push_back({"team", RuleHookValue::FromString(tag.team)});
        input.push_back({"status", RuleHookValue::FromString(statusID.Canonical())});
        input.push_back({"remaining", RuleHookValue::FromInteger(initialRemaining)});
        input.push_back({"status_index", RuleHookValue::FromInteger(static_cast<std::int64_t>(index))});
        input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
        input.push_back({"round", RuleHookValue::FromInteger(reg.get<BattleStateComponent>(ControllerEntity()).round)});
        Core::Status attrStatus = Core::Status::Ok();
        AddAttributeFields(input, reg, entity, "a_", "i_", attrStatus);
        if (!attrStatus)
          return attrStatus;
        RuleHookValue result;
        if (Core::Status hook = InvokeHook("status_process", input, result); !hook)
          return hook;
        if (result.kind != RuleHookValueKind::Integers)
          return ValidationError("battle.invalid_hook_output", "status_process must return an integer list");
        if (Core::Status valid = ValidateFlatDeltas(result.integers, options.limits.maxDeltasPerHookOutput); !valid)
          return valid;
        for (const auto& periodic : definition->periodic)
        {
          std::size_t attrIndex = 0;
          bool found = false;
          for (std::size_t i = 0; i < profile.attributes.size(); ++i)
            if (profile.attributes[i].id == periodic.attribute)
            {
              attrIndex = i;
              found = true;
              break;
            }
          if (!found)
            return ValidationError("battle.invalid_content", "Status periodic attribute is missing");
          if (Core::Status status = ApplyAttributeDelta(reg, entity, attrIndex, periodic.amount); !status)
            return status;
        }
        if (Core::Status status = ApplyFlatDeltas(reg, entity, result.integers, options.limits.maxDeltasPerHookOutput);
            !status)
          return status;
        if (Core::Status status = CheckDefeats(reg); !status)
          return status;
        bag = reg.get<StatusBag>(entity);
        if (!tag.alive)
          break;
        if (index >= bag.entries.size() || bag.entries[index].id != statusID ||
            bag.entries[index].remaining != initialRemaining)
        {
          ++index;
          continue;
        }
        --bag.entries[index].remaining;
        if (bag.entries[index].remaining <= 0)
        {
          TraceEvent("battle.status_expire:" + tag.slot + ":" + statusID.Canonical(), 0);
          Observe("battle.status_expired", tag.slot, statusID.Canonical(), 0);
          bag.entries.erase(bag.entries.begin() + static_cast<std::ptrdiff_t>(index));
        }
        else
          ++index;
      }
    }
    return Core::Status::Ok();
  }

  Core::Status EvaluateVictory(entt::registry& reg)
  {
    RuleHookInput input;
    input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
    input.push_back({"round", RuleHookValue::FromInteger(reg.get<BattleStateComponent>(ControllerEntity()).round)});
    std::set<std::string> teams;
    for (entt::entity entity : SortedParticipants(reg))
      teams.insert(reg.get<ParticipantTag>(entity).team);
    for (const std::string& team : teams)
    {
      std::int64_t alive = 0;
      for (entt::entity entity : SortedParticipants(reg))
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (tag.team == team && tag.alive)
          ++alive;
      }
      input.push_back({"alive_" + team, RuleHookValue::FromInteger(alive)});
    }
    input.push_back({"team_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(teams.size()))});
    RuleHookValue result;
    if (Core::Status hook = InvokeHook("victory_evaluate", input, result); !hook)
      return hook;
    if (result.kind != RuleHookValueKind::String)
      return ValidationError("battle.invalid_hook_output", "victory_evaluate must return an outcome token string");
    if (result.text.empty() || result.text == "continue")
      return Core::Status::Ok();
    return CompleteOutcome(reg, result.text);
  }

  Core::Status ResolveTurn(entt::registry& reg)
  {
    std::vector<entt::entity> participants = SortedParticipants(reg);
    BattleStateComponent& state = reg.get<BattleStateComponent>(ControllerEntity());
    if (profile.scheduling == Content::BattleScheduling::ATB)
    {
      for (entt::entity entity : participants)
      {
        ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        if (!tag.alive)
          continue;
        std::int64_t gain = 0;
        if (Core::Status status = CallScheduleGain(reg, entity, gain); !status)
          return status;
        ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
        std::int64_t next = 0;
        if (!Core::CheckedAddI64(readiness.readiness, gain, next))
          return ValidationError("battle.arithmetic_overflow", "Readiness accumulation overflows");
        readiness.readiness = next;
      }
    }
    else
    {
      bool anyUnacted = false;
      for (entt::entity entity : participants)
        if (reg.get<ParticipantTag>(entity).alive && !reg.get<ReadinessComponent>(entity).acted)
          anyUnacted = true;
      if (!state.roundOpen || !anyUnacted)
      {
        ++state.round;
        state.roundOpen = true;
        for (entt::entity entity : participants)
        {
          ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
          readiness.acted = false;
          if (reg.get<ParticipantTag>(entity).alive)
          {
            std::int64_t initiative = 0;
            if (Core::Status status = CallScheduleGain(reg, entity, initiative); !status)
              return status;
            readiness.readiness = initiative;
          }
        }
        TraceEvent("battle.round", static_cast<std::int64_t>(state.round));
        Observe("battle.round", {}, {}, static_cast<std::int64_t>(state.round));
      }
    }

    entt::entity actor = entt::null;
    if (profile.scheduling == Content::BattleScheduling::ATB)
    {
      for (entt::entity entity : participants)
      {
        const ParticipantTag& tag = reg.get<ParticipantTag>(entity);
        const ReadinessComponent& readiness = reg.get<ReadinessComponent>(entity);
        if (!tag.alive || readiness.readiness < profile.readyThreshold)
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
      if (Core::Status status = ProcessStatuses(reg); !status)
        return status;
      return EvaluateVictory(reg);
    }
    const ParticipantTag& actorTag = reg.get<ParticipantTag>(actor);
    TraceEvent("battle.ready:" + actorTag.slot, reg.get<ReadinessComponent>(actor).readiness);
    Observe("battle.ready", actorTag.slot, {}, reg.get<ReadinessComponent>(actor).readiness);
    if (PreventedByStatus(reg, actor))
    {
      ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
      if (profile.scheduling == Content::BattleScheduling::ATB)
        readiness.readiness = profile.readyReset;
      else
        readiness.acted = true;
      TraceEvent("battle.action_blocked:" + actorTag.slot, 0);
      Observe("battle.action_blocked", actorTag.slot, {}, 0);
      if (Core::Status status = ProcessStatuses(reg); !status)
        return status;
      return EvaluateVictory(reg);
    }

    const Content::BattleActionDefinition* action = nullptr;
    std::optional<std::size_t> explicitTarget;
    const bool enemy = actorTag.controller == Content::BattleController::Enemy;
    if (enemy)
    {
      const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
      RuleHookInput input;
      input.push_back({"actor", RuleHookValue::FromInteger(static_cast<std::int64_t>(actorTag.index))});
      input.push_back({"team", RuleHookValue::FromString(actorTag.team)});
      input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
      input.push_back({"round", RuleHookValue::FromInteger(state.round)});
      input.push_back({"action_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(loadout.size()))});
      for (std::size_t index = 0; index < loadout.size(); ++index)
        input.push_back({"action_" + std::to_string(index), RuleHookValue::FromString(LocalToken(loadout[index]))});
      input.push_back(
        {"participant_count", RuleHookValue::FromInteger(static_cast<std::int64_t>(participants.size()))});
      std::vector<std::int64_t> candidates;
      for (entt::entity candidate : participants)
      {
        const ParticipantTag& candidateTag = reg.get<ParticipantTag>(candidate);
        if (candidateTag.alive && candidateTag.team != actorTag.team)
          candidates.push_back(static_cast<std::int64_t>(candidateTag.index));
      }
      input.push_back({"candidates", RuleHookValue::FromIntegers(std::move(candidates))});
      Core::Status attrStatus = Core::Status::Ok();
      AddAttributeFields(input, reg, actor, "a_", "i_", attrStatus);
      if (!attrStatus)
        return attrStatus;
      RuleHookValue choice;
      if (Core::Status status = InvokeHook("enemy_decision", input, choice); !status)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
        return status;
      }
      if (choice.kind != RuleHookValueKind::Integers)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
        return ValidationError("battle.invalid_enemy_decision", "enemy_decision must return an integer list");
      }
      if (Core::Status status = ValidateDecision(reg, actor, choice.integers, action, explicitTarget); !status)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
        return status;
      }
    }
    else
    {
      PendingActionComponent& pending = reg.get<PendingActionComponent>(actor);
      if (pending.pending)
      {
        action = FindAction(pending.action);
        explicitTarget = pending.target;
        pending = PendingActionComponent{};
        if (activePendingActions > 0)
          --activePendingActions;
      }
      else
      {
        const auto& loadout = reg.get<LoadoutComponent>(actor).actions;
        for (const Content::ContentID& candidateID : loadout)
        {
          const auto* candidate = FindAction(candidateID);
          if (candidate == nullptr)
            continue;
          if (CheckCost(reg, actor, *candidate))
          {
            action = candidate;
            break;
          }
        }
        if (action == nullptr)
        {
          ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
          if (profile.scheduling == Content::BattleScheduling::ATB)
            readiness.readiness = profile.readyReset;
          else
            readiness.acted = true;
          TraceEvent("battle.action_skipped:" + actorTag.slot, 0);
          Observe("battle.action_skipped", actorTag.slot, {}, 0);
          if (Core::Status status = ProcessStatuses(reg); !status)
            return status;
          return EvaluateVictory(reg);
        }
      }
      if (action == nullptr)
        return ValidationError("battle.invalid_action", "Staged action definition is missing");
    }

    // Validate native eligibility and costs before target selection hook or mutations.
    if (Core::Status status = CheckCost(reg, actor, *action); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
      }
      return status;
    }
    Impl::ResolvedTargets targets;
    if (Core::Status status = SelectTargets(reg, actor, *action, explicitTarget, targets); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
      }
      return status;
    }
    if (Core::Status status = ActionEligibleHook(reg, actor, targets.entities.front(), *action); !status)
    {
      if (enemy)
      {
        state.failed = true;
        lifecycle = BattleLifecycle::Failed;
      }
      return status;
    }

    std::uint64_t roll = 0;
    if (action->rollBound > 0)
    {
      Sim::SimulationContext* context = activeContext;
      if (context == nullptr)
        return ValidationError("battle.invalid_state", "Battle tick context is unavailable");
      if (Core::Status status = context->DrawBounded("battle", static_cast<std::uint64_t>(action->rollBound), roll);
          !status)
        return status;
      ++rngDraws;
      TraceEvent("battle.roll:" + action->id.Canonical(), static_cast<std::int64_t>(roll));
      Observe("battle.rng_draw", action->id.Canonical(), "battle", static_cast<std::int64_t>(roll));
    }

    for (entt::entity selected : targets.entities)
      Observe("battle.target_selected", actorTag.slot, reg.get<ParticipantTag>(selected).slot,
              static_cast<std::int64_t>(reg.get<ParticipantTag>(selected).index));
    // Precompute all target hook outputs and movement before mutation.
    struct TargetPlan final
    {
      entt::entity target{};
      std::vector<std::int64_t> baseDeltas{};
      std::vector<std::int64_t> hookDeltas{};
    };
    std::vector<TargetPlan> plans;
    for (entt::entity target : targets.entities)
    {
      const ParticipantTag& targetTag = reg.get<ParticipantTag>(target);
      TargetPlan plan;
      plan.target = target;
      for (const auto& delta : action->baseDeltas)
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
          return ValidationError("battle.invalid_content", "Action base delta attribute is missing");
        plan.baseDeltas.push_back(static_cast<std::int64_t>(index));
        plan.baseDeltas.push_back(delta.amount);
      }
      RuleHookInput input;
      input.push_back({"actor", RuleHookValue::FromInteger(static_cast<std::int64_t>(actorTag.index))});
      input.push_back({"team", RuleHookValue::FromString(actorTag.team)});
      input.push_back({"action", RuleHookValue::FromString(action->id.Canonical())});
      input.push_back({"target", RuleHookValue::FromInteger(static_cast<std::int64_t>(targetTag.index))});
      input.push_back({"target_team", RuleHookValue::FromString(targetTag.team)});
      input.push_back({"actor_x", RuleHookValue::FromInteger(reg.get<PositionComponent>(actor).x)});
      input.push_back({"actor_y", RuleHookValue::FromInteger(reg.get<PositionComponent>(actor).y)});
      input.push_back({"target_x", RuleHookValue::FromInteger(reg.get<PositionComponent>(target).x)});
      input.push_back({"target_y", RuleHookValue::FromInteger(reg.get<PositionComponent>(target).y)});
      input.push_back({"roll", RuleHookValue::FromInteger(static_cast<std::int64_t>(roll))});
      input.push_back({"tick", RuleHookValue::FromInteger(static_cast<std::int64_t>(simulation.CurrentTick()))});
      input.push_back({"round", RuleHookValue::FromInteger(state.round)});
      input.push_back({"status_count", RuleHookValue::FromInteger(
                                         static_cast<std::int64_t>(reg.get<StatusBag>(target).entries.size()))});
      Core::Status attrStatus = Core::Status::Ok();
      AddAttributeFields(input, reg, actor, "a_", "i_", attrStatus);
      if (!attrStatus)
        return attrStatus;
      AddAttributeFields(input, reg, target, "t_", "t_i_", attrStatus);
      if (!attrStatus)
        return attrStatus;
      RuleHookValue result;
      if (Core::Status status = InvokeHook("resolve_action", input, result); !status)
        return status;
      if (result.kind != RuleHookValueKind::Integers)
        return ValidationError("battle.invalid_hook_output", "resolve_action must return an integer list");
      if (Core::Status valid = ValidateFlatDeltas(result.integers, options.limits.maxDeltasPerHookOutput); !valid)
        return valid;
      plan.hookDeltas = result.integers;
      plans.push_back(std::move(plan));
    }

    std::int64_t moveDx = action->moveDx;
    std::int64_t moveDy = action->moveDy;
    bool moveRefused = false;
    if (moveDx != 0 || moveDy != 0)
    {
      const Core::Status moveStatus = MovementHook(reg, actor, action, moveDx, moveDy);
      if (!moveStatus)
      {
        if (moveStatus.Diagnostics().front().code == "battle.movement_refused")
          moveRefused = true;
        else
          return moveStatus;
      }
    }

    if (Core::Status status = ApplyCosts(reg, actor, *action); !status)
      return status;
    for (const TargetPlan& plan : plans)
    {
      if (Core::Status status =
            ApplyFlatDeltas(reg, plan.target, plan.baseDeltas, options.limits.maxDeltasPerHookOutput);
          !status)
        return status;
      if (Core::Status status =
            ApplyFlatDeltas(reg, plan.target, plan.hookDeltas, options.limits.maxDeltasPerHookOutput);
          !status)
        return status;
    }
    for (const TargetPlan& plan : plans)
    {
      if (!action->appliesStatus.has_value())
        break;
      if (Core::Status status =
            ApplyStatus(reg, plan.target, *action->appliesStatus, action->statusTurns, actorTag.slot);
          !status)
        return status;
    }
    if (moveDx != 0 || moveDy != 0)
    {
      if (moveRefused)
      {
        TraceEvent("battle.movement_refused:" + actorTag.slot, 0);
        Observe("battle.movement_refused", actorTag.slot, action->id.Canonical(), 0);
      }
      else if (Core::Status status = ApplyPosition(reg, actor, moveDx, moveDy); !status)
        return status;
    }
    if (Core::Status status = CheckDefeats(reg); !status)
      return status;
    ReadinessComponent& readiness = reg.get<ReadinessComponent>(actor);
    if (profile.scheduling == Content::BattleScheduling::ATB)
      readiness.readiness = profile.readyReset;
    else
      readiness.acted = true;
    TraceEvent("battle.action_resolve:" + actorTag.slot + ":" + action->id.Canonical(),
               static_cast<std::int64_t>(plans.size()));
    Observe("battle.action_resolved", actorTag.slot, action->id.Canonical(), static_cast<std::int64_t>(plans.size()));
    if (Core::Status status = ProcessStatuses(reg); !status)
      return status;
    return EvaluateVictory(reg);
  }

  Sim::SimulationContext* activeContext{nullptr};

  Core::Status RunTick(Sim::SimulationContext& context)
  {
    if (lifecycle != BattleLifecycle::Active)
      return RefusedError("battle.not_active", "Battle session is not active");
    if (simulation.CurrentTick() >= options.limits.maxTicks)
    {
      lifecycle = BattleLifecycle::Failed;
      return ResourceError("battle.tick_limit_exceeded", "Battle tick limit is exhausted");
    }
    hookCallsThisTick = 0;
    activeContext = &context;
    struct ContextGuard final
    {
      Sim::SimulationContext** slot;
      ~ContextGuard() { *slot = nullptr; }
    } guard{&activeContext};
    entt::registry& reg = ComponentRegistry::Registry(context.Entities());
    if (!LifecycleActiveGuard())
      return RefusedError("battle.not_active", "Battle session is not active");
    Core::Status status = ResolveTurn(reg);
    (void)context;
    return status;
  }

  bool LifecycleActiveGuard() const noexcept { return lifecycle == BattleLifecycle::Active; }

  void EmitSemantic(std::string& out) const
  {
    out += "battle-v1\nprovider=" + providerID.Canonical() + " version=" + std::to_string(profile.providerVersion) +
           " tag=" + profile.providerTag + "\n";
    out += "encounter=" + encounterID.Canonical() + " lifecycle=" + ToString(lifecycle) + "\n";
    out += "tick=" + std::to_string(simulation.CurrentTick()) + " round=" + std::to_string(RoundValue()) + "\n";
    out += "seed=" + std::to_string(options.seed) + " rng_draws=" + std::to_string(rngDraws) + "\n";
    std::uint64_t rngState = 0;
    if (simulation.RNG().State("battle", rngState))
      out += "rng_state=" + Core::HexU64(rngState, false) + "\n";
    for (const BattleParticipantInfo& info : const_cast<Impl*>(this)->BuildParticipants())
    {
      out +=
        "participant=" + info.slot + " index=" + std::to_string(info.index) + " char=" + info.character.Canonical() +
        " team=" + info.team + " ctrl=" + Content::ToString(info.controller) + " alive=" + (info.alive ? "1" : "0") +
        " pos=" + std::to_string(info.x) + "," + std::to_string(info.y) + " ready=" + std::to_string(info.readiness) +
        " acted=" + (info.acted ? "1" : "0") +
        " pending=" + (info.pendingAction.has_value() ? info.pendingAction->Canonical() : std::string("none")) + "\n";
      for (const auto& attribute : info.attributes)
        out += "  attr=" + attribute.id.Canonical() + " base=" + std::to_string(attribute.value) +
               " eff=" + std::to_string(attribute.effective) + "\n";
      for (const auto& status : info.statuses)
        out += "  status=" + status.id.Canonical() + " remaining=" + std::to_string(status.remaining) + "\n";
      for (const auto& equipped : info.equipment)
        out += "  equip=" + equipped.Canonical() + "\n";
    }
    for (const BattleObservation& observation : observations)
      out += "obs=" + observation.kind + ":" + observation.subject + ":" + observation.key + "=" +
             std::to_string(observation.value) + "\n";
    if (outcome.has_value())
    {
      out += "outcome=" + outcome->outcome + " success=" + (outcome->success ? "1" : "0") +
             " token=" + outcome->battleToken + "\n";
      for (const auto& reward : outcome->rewards)
        out += "  reward=" + reward.token + ":" + reward.counter.target.Canonical() + "=" +
               std::to_string(reward.amount) + "\n";
      for (const auto& consequence : outcome->consequences)
        out += "  consequence=" + consequence.token + ":" + consequence.flag.target.Canonical() + "=" +
               (consequence.value ? "1" : "0") + "\n";
      for (const auto& grant : outcome->progression)
        out += "  progression=" + grant.character.Canonical() + "=" + std::to_string(grant.experience) + "\n";
    }
  }

  std::size_t ParticipantCountInternal() const noexcept { return entityOrder.size(); }

  std::vector<BattleParticipantInfo> BuildParticipants()
  {
    std::vector<BattleParticipantInfo> result;
    if (controllerHandle == Sim::EntityID{})
      return result;
    entt::registry& reg = Registry();
    hookCallsThisTick = 0;
    for (entt::entity entity : SortedParticipants(reg))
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
      info.handle = entityOrder[tag.index];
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
      info.actionPending = pending.pending;
      if (pending.pending)
        info.pendingAction = pending.action;
      for (std::size_t index = 0; index < attributes.entries.size(); ++index)
      {
        BattleAttributeValue value;
        value.id = attributes.entries[index].id;
        value.value = attributes.entries[index].base;
        std::int64_t effective = value.value;
        const Core::Status status = EffectiveValue(reg, entity, index, effective);
        value.effective = status ? effective : value.value;
        info.attributes.push_back(std::move(value));
      }
      for (const auto& status : statuses.entries)
        info.statuses.push_back(BattleStatusValue{status.id, status.remaining});
      info.equipment = equipment.equipped;
      info.actions = loadout.actions;
      if (const auto* character = FindCharacter(tag.character))
        info.tags = character->tags;
      result.push_back(std::move(info));
    }
    return result;
  }

  std::uint64_t RoundValue() const
  {
    entt::registry& reg = const_cast<Impl*>(this)->Registry();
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

Core::Status BattleSession::Create(std::shared_ptr<const Content::ResolvedContent> resolved,
                                   const Content::ContentID& providerID, const Content::ContentID& encounterID,
                                   BattleOptions options, std::unique_ptr<BattleSession>& out)
{
  out.reset();
  if (resolved == nullptr)
    return ValidationError("battle.invalid_content", "Resolved content is required");
  if (providerID.Family().Value() != Content::BattleProfileFamily)
    return ValidationError("battle.provider_missing", "Provider identity must use family battle.profile");
  const Content::ContentDefinition* definition = resolved->Find(providerID);
  if (definition == nullptr)
    return ValidationError("battle.provider_missing", "Battle provider profile was not found in resolved content");
  const auto* profile = std::get_if<Content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return ValidationError("battle.provider_missing", "Provider identity is not a battle profile definition");
  if (options.battleID.empty() || options.battleID.size() > 128)
    return ValidationError("battle.invalid_content", "Battle identifier must be non-empty and bounded");
  if (options.seed == 0)
    options.seed = 1;
  if (Core::Status status = Content::ValidateBattleProfile(*profile, {}); !status)
    return ValidationError("battle.invalid_content", status.Diagnostics().empty()
                                                       ? "Battle profile is invalid"
                                                       : status.Diagnostics().front().message);
  const Content::BattleEncounterDefinition* encounter = nullptr;
  for (const auto& candidate : profile->encounters)
    if (candidate.id == encounterID)
      encounter = &candidate;
  if (encounter == nullptr)
    return ValidationError("battle.encounter_missing", "Encounter is not declared by the selected provider profile");
  if (encounter->participants.size() > options.limits.maxParticipants)
    return ResourceError("battle.limit_exceeded", "Encounter participant count exceeds the configured limit");
  if (profile->attributes.size() > options.limits.maxAttributesPerParticipant)
    return ResourceError("battle.limit_exceeded", "Attribute count exceeds the configured limit");
  for (const auto& character : profile->characters)
    if (character.actions.size() > options.limits.maxActionsPerParticipant)
      return ResourceError("battle.limit_exceeded", "Action loadout exceeds the configured limit");

  auto session = std::unique_ptr<BattleSession>(new BattleSession(std::make_unique<Impl>()));
  Impl& impl = *session->impl_;
  impl.resolved = resolved;
  impl.profile = *profile;
  impl.encounter = *encounter;
  impl.providerID = providerID;
  impl.encounterID = encounterID;
  impl.options = options;
  impl.options.hookLimits.maxInputFields = std::max<std::size_t>(impl.options.hookLimits.maxInputFields, 512);

  std::unique_ptr<Scripting::RuleRuntime> runtime;
  const Core::Status runtimeStatus = Scripting::RuleRuntime::Create(
    *resolved, profile->script.target, options.scriptSources, options.scriptGrants, options.hookLimits, runtime);
  if (!runtimeStatus)
    return runtimeStatus;
  for (const auto& binding : profile->hooks)
    if (!runtime->HasFunction(binding.function))
      return ValidationError("battle.hook_function_missing",
                             "Hook '" + binding.hook + "' references missing function '" + binding.function + "'");
  impl.rules = std::move(runtime);

  Impl* raw = &impl;
  if (Core::Status status =
        impl.simulation.RegisterSystem(Sim::SimulationPhase::Simulate, "battle-runtime",
                                       [raw](Sim::SimulationContext& context) { return raw->RunTick(context); });
      !status)
    return status;
  if (Core::Status status = impl.simulation.AddRNGStream("battle", options.seed); !status)
    return status;
  if (Core::Status status = impl.simulation.Initialize(resolved); !status)
    return status;
  if (Core::Status status =
        impl.simulation.ConfigureTrace(Sim::TraceOptions{options.enableTrace, options.maxTraceEvents});
      !status)
    return status;
  impl.lifecycle = BattleLifecycle::Active;
  if (Core::Status status = impl.InitializeParticipants(); !status)
    return status;
  raw->TraceEvent("battle.start:" + providerID.Canonical() + ":" + encounterID.Canonical(),
                  static_cast<std::int64_t>(options.seed));
  raw->Observe("battle.entry", encounterID.Canonical(), providerID.Canonical(),
               static_cast<std::int64_t>(options.seed));
  out = std::move(session);
  return Core::Status::Ok();
}

Core::Status BattleSession::AdvanceTick()
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::Active)
    return RefusedError("battle.not_active", "Battle session is not active");
  return impl_->simulation.AdvanceTick();
}

Core::Status BattleSession::SubmitAction(Sim::EntityID actor, const Content::ContentID& action,
                                         std::optional<Sim::EntityID> target)
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::Active)
    return RefusedError("battle.not_active", "Battle session is not active");
  entt::entity actorEntity = entt::null;
  if (Core::Status status = impl_->ResolveParticipant(actor, actorEntity); !status)
    return ValidationError("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->Registry();
  if (!reg.all_of<ParticipantTag>(actorEntity))
    return ValidationError("battle.invalid_participant", "Handle does not identify a battle participant");
  const ParticipantTag& tag = reg.get<ParticipantTag>(actorEntity);
  if (!tag.alive)
    return ValidationError("battle.invalid_participant", "Actor is defeated");
  if (tag.controller == Content::BattleController::Enemy)
    return RefusedError("battle.invalid_decision", "Enemy-controlled participants use provider enemy decisions");
  if (impl_->PreventedByStatus(reg, actorEntity))
    return RefusedError("battle.action_not_eligible", "Active status prevents action submission");
  const auto& loadout = reg.get<LoadoutComponent>(actorEntity).actions;
  if (std::find(loadout.begin(), loadout.end(), action) == loadout.end())
    return ValidationError("battle.invalid_action", "Action is not present in the actor loadout");
  const auto* actionDef = impl_->FindAction(action);
  if (actionDef == nullptr)
    return ValidationError("battle.invalid_action", "Action definition is missing");
  PendingActionComponent& pending = reg.get<PendingActionComponent>(actorEntity);
  if (pending.pending)
    return ValidationError("battle.action_already_pending", "Actor already has a staged action");
  if (impl_->activePendingActions >= impl_->options.limits.maxPendingActions)
    return ResourceError("battle.limit_exceeded", "Pending action capacity is exhausted");

  std::optional<std::size_t> targetIndex;
  entt::entity targetEntity = entt::null;
  if (target.has_value())
  {
    if (Core::Status status = impl_->ResolveParticipant(*target, targetEntity); !status)
      return ValidationError("battle.invalid_target", "Target handle is invalid, foreign or stale");
    if (!reg.all_of<ParticipantTag>(targetEntity))
      return ValidationError("battle.invalid_target", "Handle does not identify a battle participant");
    if (Core::Status status = impl_->ValidateTargetForAction(reg, actorEntity, targetEntity, *actionDef); !status)
      return status;
    targetIndex = reg.get<ParticipantTag>(targetEntity).index;
  }
  if (Core::Status status = impl_->CheckCost(reg, actorEntity, *actionDef); !status)
    return status;
  entt::entity validationTarget = actorEntity;
  if (targetIndex.has_value())
    validationTarget = targetEntity;
  else if (actionDef->targetMode == Content::BattleTargetMode::Enemy ||
           actionDef->targetMode == Content::BattleTargetMode::Ally)
  {
    Impl::ResolvedTargets targets;
    if (Core::Status status = impl_->SelectTargets(reg, actorEntity, *actionDef, std::nullopt, targets); !status)
      return status;
    validationTarget = targets.entities.front();
  }
  if (Core::Status status = impl_->ActionEligibleHook(reg, actorEntity, validationTarget, *actionDef); !status)
    return status;
  pending.pending = true;
  pending.action = action;
  pending.target = targetIndex;
  ++impl_->activePendingActions;
  impl_->TraceEvent("battle.action_submit:" + tag.slot + ":" + action.Canonical(),
                    targetIndex.has_value() ? static_cast<std::int64_t>(*targetIndex) : -1);
  impl_->Observe("battle.action_submitted", tag.slot, action.Canonical(),
                 targetIndex.has_value() ? static_cast<std::int64_t>(*targetIndex) : -1);
  return Core::Status::Ok();
}

Core::Status BattleSession::CancelAction(Sim::EntityID actor)
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::Active)
    return RefusedError("battle.not_active", "Battle session is not active");
  entt::entity actorEntity = entt::null;
  if (Core::Status status = impl_->ResolveParticipant(actor, actorEntity); !status)
    return ValidationError("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  if (!impl_->Registry().all_of<ParticipantTag>(actorEntity))
    return ValidationError("battle.invalid_participant", "Handle does not identify a battle participant");
  PendingActionComponent& pending = impl_->Registry().get<PendingActionComponent>(actorEntity);
  if (!pending.pending)
    return ValidationError("battle.no_pending_action", "Actor has no staged action");
  pending = PendingActionComponent{};
  if (impl_->activePendingActions > 0)
    --impl_->activePendingActions;
  impl_->TraceEvent("battle.action_cancel:" + impl_->Registry().get<ParticipantTag>(actorEntity).slot, 0);
  return Core::Status::Ok();
}

Core::Status BattleSession::RequestMove(Sim::EntityID actor, std::int64_t dx, std::int64_t dy)
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::Active)
    return RefusedError("battle.not_active", "Battle session is not active");
  if (dx < -1024 || dx > 1024 || dy < -1024 || dy > 1024)
    return ValidationError("battle.invalid_movement", "Requested movement delta is outside the bounded plane");
  entt::entity actorEntity = entt::null;
  if (Core::Status status = impl_->ResolveParticipant(actor, actorEntity); !status)
    return ValidationError("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->Registry();
  if (!reg.all_of<ParticipantTag>(actorEntity) || !reg.get<ParticipantTag>(actorEntity).alive)
    return ValidationError("battle.invalid_participant", "Actor is not a living battle participant");
  std::int64_t adjustedDx = dx;
  std::int64_t adjustedDy = dy;
  if (Core::Status status = impl_->MovementHook(reg, actorEntity, nullptr, adjustedDx, adjustedDy); !status)
    return status;
  return impl_->ApplyPosition(reg, actorEntity, adjustedDx, adjustedDy);
}

Core::Status BattleSession::Equip(Sim::EntityID actor, const Content::ContentID& equipment)
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  if (impl_->lifecycle != BattleLifecycle::Active)
    return RefusedError("battle.not_active", "Battle session is not active");
  entt::entity actorEntity = entt::null;
  if (Core::Status status = impl_->ResolveParticipant(actor, actorEntity); !status)
    return ValidationError("battle.invalid_participant", "Actor handle is invalid, foreign or stale");
  entt::registry& reg = impl_->Registry();
  if (!reg.all_of<ParticipantTag>(actorEntity) || !reg.get<ParticipantTag>(actorEntity).alive)
    return ValidationError("battle.invalid_participant", "Actor is not a living battle participant");
  const auto* equipmentDef = impl_->FindEquipment(equipment);
  if (equipmentDef == nullptr)
    return ValidationError("battle.unknown_equipment", "Equipment definition is not declared by the provider");
  const ParticipantTag& tag = reg.get<ParticipantTag>(actorEntity);
  const auto* character = impl_->FindCharacter(tag.character);
  if (character == nullptr || std::find(character->equipmentSlots.begin(), character->equipmentSlots.end(),
                                        equipmentDef->slot) == character->equipmentSlots.end())
    return ValidationError("battle.ineligible_equipment", "Character does not accept the equipment slot");
  EquipmentBag saved = reg.get<EquipmentBag>(actorEntity);
  EquipmentBag& bag = reg.get<EquipmentBag>(actorEntity);
  for (auto& equipped : bag.equipped)
  {
    const auto* existing = impl_->FindEquipment(equipped);
    if (existing != nullptr && existing->slot == equipmentDef->slot)
    {
      equipped = equipment;
      std::sort(bag.equipped.begin(), bag.equipped.end(),
                [](const Content::ContentID& first, const Content::ContentID& second)
                { return first.Canonical() < second.Canonical(); });
      bool exists = false;
      for (std::size_t i = 0; i + 1u < bag.equipped.size(); ++i)
        if (bag.equipped[i] == bag.equipped[i + 1u])
          exists = true;
      if (exists)
        bag.equipped.erase(std::unique(bag.equipped.begin(), bag.equipped.end(),
                                       [](const Content::ContentID& first, const Content::ContentID& second)
                                       { return first == second; }),
                           bag.equipped.end());
      break;
    }
  }
  if (std::find(saved.equipped.begin(), saved.equipped.end(), equipment) == saved.equipped.end() &&
      std::none_of(bag.equipped.begin(), bag.equipped.end(),
                   [&](const Content::ContentID& id) { return id == equipment; }))
  {
    const auto existingSlot = std::find_if(saved.equipped.begin(), saved.equipped.end(),
                                           [&](const Content::ContentID& id)
                                           {
                                             const auto* existing = impl_->FindEquipment(id);
                                             return existing != nullptr && existing->slot == equipmentDef->slot;
                                           });
    if (existingSlot == saved.equipped.end())
      bag.equipped.push_back(equipment);
    std::sort(bag.equipped.begin(), bag.equipped.end(),
              [](const Content::ContentID& first, const Content::ContentID& second)
              { return first.Canonical() < second.Canonical(); });
  }
  const AttributeBag& attributes = reg.get<AttributeBag>(actorEntity);
  for (std::size_t index = 0; index < attributes.entries.size(); ++index)
  {
    std::int64_t value = 0;
    const Core::Status status = impl_->EffectiveValue(reg, actorEntity, index, value);
    if (!status)
    {
      reg.get<EquipmentBag>(actorEntity) = std::move(saved);
      return status;
    }
  }
  impl_->TraceEvent("battle.equip:" + tag.slot + ":" + equipment.Canonical(), 0);
  impl_->Observe("battle.equipment_changed", tag.slot, equipment.Canonical(), 0);
  return Core::Status::Ok();
}

BattleLifecycle BattleSession::Lifecycle() const noexcept
{
  return impl_ == nullptr ? BattleLifecycle::Failed : impl_->lifecycle;
}
const std::optional<BattleOutcome>& BattleSession::Outcome() const noexcept
{
  static const std::optional<BattleOutcome> None{};
  return impl_ == nullptr ? None : impl_->outcome;
}
const Content::ContentID& BattleSession::ProviderID() const noexcept
{
  static const Content::ContentID Empty{};
  return impl_ == nullptr ? Empty : impl_->providerID;
}
const Content::ContentID& BattleSession::EncounterID() const noexcept
{
  static const Content::ContentID Empty{};
  return impl_ == nullptr ? Empty : impl_->encounterID;
}
std::uint32_t BattleSession::ProviderVersion() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->profile.providerVersion;
}
std::string_view BattleSession::ProviderTag() const noexcept
{
  return impl_ == nullptr ? std::string_view{} : std::string_view(impl_->profile.providerTag);
}
std::uint64_t BattleSession::Tick() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->simulation.CurrentTick();
}
std::uint64_t BattleSession::Round() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->RoundValue();
}
std::size_t BattleSession::ParticipantCount() const noexcept
{
  return impl_ == nullptr ? 0 : impl_->entityOrder.size();
}
const std::vector<BattleObservation>& BattleSession::Observations() const noexcept
{
  static const std::vector<BattleObservation> Empty{};
  return impl_ == nullptr ? Empty : impl_->observations;
}
Scripting::RuleHookStats BattleSession::HookStats() const
{
  return impl_ == nullptr || impl_->rules == nullptr ? Scripting::RuleHookStats{} : impl_->rules->Stats();
}
const Sim::Simulation& BattleSession::Simulation() const noexcept
{
  return impl_->simulation;
}
const Content::BattleProfileDefinition& BattleSession::Profile() const noexcept
{
  static const Content::BattleProfileDefinition Empty{};
  return impl_ == nullptr ? Empty : impl_->profile;
}

std::vector<BattleParticipantInfo> BattleSession::Participants() const
{
  if (impl_ == nullptr)
    return {};
  return const_cast<Impl*>(impl_.get())->BuildParticipants();
}

std::optional<BattleParticipantInfo> BattleSession::Participant(Sim::EntityID handle) const
{
  if (impl_ == nullptr)
    return std::nullopt;
  entt::entity entity = entt::null;
  if (!impl_->ResolveParticipant(handle, entity))
    return std::nullopt;
  if (!impl_->Registry().all_of<ParticipantTag>(entity))
    return std::nullopt;
  const std::vector<BattleParticipantInfo> all = Participants();
  for (const auto& info : all)
    if (info.handle == handle)
      return info;
  return std::nullopt;
}

Core::Status BattleSession::ConfigureTrace(bool enabled, std::size_t maxEvents)
{
  if (impl_ == nullptr)
    return ValidationError("battle.invalid_state", "Battle session is unavailable");
  return impl_->simulation.ConfigureTrace(Sim::TraceOptions{enabled, maxEvents});
}

std::string BattleSession::SemanticText() const
{
  std::string out;
  if (impl_ == nullptr)
    return out;
  Impl& impl = *const_cast<Impl*>(impl_.get());
  impl.EmitSemantic(out);
  return out;
}

std::uint64_t BattleSession::SemanticFingerprint() const
{
  return Core::FNV1a64(SemanticText());
}

Core::Status ValidateBattleCampaignState(const Content::ResolvedContent& resolved, const BattleCampaignState& state)
{
  const auto hasCharacter = [&](const Content::ContentID& id)
  {
    for (const Content::ResolvedDefinition& entry : resolved.Definitions())
    {
      const auto* profile = std::get_if<Content::BattleProfileDefinition>(&entry.definition);
      if (profile != nullptr &&
          std::any_of(profile->characters.begin(), profile->characters.end(),
                      [&id](const Content::BattleCharacterDefinition& character) { return character.id == id; }))
        return true;
    }
    return false;
  };
  const auto hasEquipment = [&](const Content::ContentID& id)
  {
    for (const Content::ResolvedDefinition& entry : resolved.Definitions())
    {
      const auto* profile = std::get_if<Content::BattleProfileDefinition>(&entry.definition);
      if (profile != nullptr &&
          std::any_of(profile->equipment.begin(), profile->equipment.end(),
                      [&id](const Content::BattleEquipmentDefinition& equipment) { return equipment.id == id; }))
        return true;
    }
    return false;
  };
  for (std::size_t index = 0; index < state.roster.size(); ++index)
  {
    const BattleCampaignState::RosterEntry& entry = state.roster[index];
    if (entry.character.Family().Value() != Content::BattleCharacterFamily || !hasCharacter(entry.character) ||
        entry.experience < 0 || entry.level < 1 ||
        (index > 0u && !(state.roster[index - 1u].character < entry.character)))
      return ValidationError("battle.invalid_campaign_state",
                             "Persistent battle roster entry is invalid, duplicated or unsorted");
    for (std::size_t equipmentIndex = 0; equipmentIndex < entry.equipment.size(); ++equipmentIndex)
    {
      const Content::ContentID& equipment = entry.equipment[equipmentIndex];
      if (equipment.Family().Value() != Content::BattleEquipmentFamily || !hasEquipment(equipment) ||
          (equipmentIndex > 0u && !(entry.equipment[equipmentIndex - 1u] < equipment)))
        return ValidationError("battle.invalid_campaign_state",
                               "Persistent battle roster equipment is unavailable, duplicated or unsorted");
    }
  }
  for (std::size_t index = 0; index < state.appliedOutcomes.size(); ++index)
  {
    const std::string& token = state.appliedOutcomes[index];
    if (token.empty() || (index > 0u && state.appliedOutcomes[index - 1u] == token))
      return ValidationError("battle.invalid_campaign_state",
                             "Persistent applied-outcome ledger contains an empty or duplicate token");
  }
  for (std::size_t index = 0; index < state.counterTotals.size(); ++index)
  {
    const Content::ContentID& id = state.counterTotals[index].first;
    const Content::ContentDefinition* definition = resolved.Find(id);
    if (id.Family().Value() != Content::CampaignCounterFamily || definition == nullptr ||
        std::get_if<Content::CampaignCounterDefinition>(definition) == nullptr ||
        (index > 0u && !(state.counterTotals[index - 1u].first < id)))
      return ValidationError(
        "battle.invalid_campaign_state",
        "Persistent battle counter totals reference an unavailable, duplicate or unsorted counter");
  }
  for (std::size_t index = 0; index < state.flagValues.size(); ++index)
  {
    const Content::ContentID& id = state.flagValues[index].first;
    const Content::ContentDefinition* definition = resolved.Find(id);
    if (id.Family().Value() != Content::CampaignFlagFamily || definition == nullptr ||
        std::get_if<Content::CampaignFlagDefinition>(definition) == nullptr ||
        (index > 0u && !(state.flagValues[index - 1u].first < id)))
      return ValidationError("battle.invalid_campaign_state",
                             "Persistent battle flag values reference an unavailable, duplicate or unsorted flag");
  }
  return Core::Status::Ok();
}

Core::Status ApplyBattleOutcome(const Content::ResolvedContent& resolved, const BattleOutcome& outcome,
                                BattleCampaignState& state)
{
  if (outcome.battleToken.empty() || outcome.provider.Family().Value() != Content::BattleProfileFamily)
    return ValidationError("battle.invalid_outcome", "Battle outcome token or provider identity is invalid");
  if (std::find(state.appliedOutcomes.begin(), state.appliedOutcomes.end(), outcome.battleToken) !=
      state.appliedOutcomes.end())
    return RefusedError("battle.outcome_already_applied", "Battle outcome has already been applied");
  const Content::ContentDefinition* definition = resolved.Find(outcome.provider);
  if (definition == nullptr)
    return ValidationError("battle.invalid_outcome", "Battle outcome references a missing provider profile");
  const auto* profile = std::get_if<Content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return ValidationError("battle.invalid_outcome", "Battle outcome provider is not a battle profile");
  const Content::BattleEncounterDefinition* encounter = nullptr;
  for (const auto& candidate : profile->encounters)
    if (candidate.id == outcome.encounter)
      encounter = &candidate;
  if (encounter == nullptr)
    return ValidationError("battle.invalid_outcome", "Battle outcome encounter is missing from the provider");
  const Content::BattleAttributeDefinition* levelAttribute = nullptr;
  for (const auto& attribute : profile->attributes)
    if (attribute.id == profile->progressionAttribute)
      levelAttribute = &attribute;
  if (levelAttribute == nullptr)
    return ValidationError("battle.invalid_outcome", "Provider progression attribute is missing");

  BattleCampaignState next = state;
  for (const BattleReward& reward : outcome.rewards)
  {
    if (reward.counter.expectedFamily.Value() != Content::CampaignCounterFamily || reward.amount < 0)
      return ValidationError("battle.invalid_outcome", "Reward reference or amount is invalid");
    const Content::ContentDefinition* counterDef = resolved.Find(reward.counter.target);
    const auto* counter = counterDef == nullptr ? nullptr : std::get_if<Content::CampaignCounterDefinition>(counterDef);
    if (counter == nullptr)
      return ValidationError("battle.invalid_outcome", "Reward references an unknown campaign counter");
    std::int64_t current = counter->initialValue;
    bool found = false;
    for (auto& [id, total] : next.counterTotals)
      if (id == reward.counter.target)
      {
        current = total;
        found = true;
        break;
      }
    std::int64_t updated = 0;
    if (!Core::CheckedAddI64(current, reward.amount, updated))
      return ValidationError("battle.arithmetic_overflow", "Reward counter total overflows");
    if (updated < counter->minimum || updated > counter->maximum)
      return ValidationError("battle.invalid_outcome", "Reward counter total exceeds authored bounds");
    if (found)
    {
      for (auto& [id, total] : next.counterTotals)
        if (id == reward.counter.target)
          total = updated;
    }
    else
      next.counterTotals.emplace_back(reward.counter.target, updated);
  }
  for (const BattleConsequence& consequence : outcome.consequences)
  {
    if (consequence.flag.expectedFamily.Value() != Content::CampaignFlagFamily)
      return ValidationError("battle.invalid_outcome", "Consequence reference is invalid");
    const Content::ContentDefinition* flagDef = resolved.Find(consequence.flag.target);
    const auto* flag = flagDef == nullptr ? nullptr : std::get_if<Content::CampaignFlagDefinition>(flagDef);
    if (flag == nullptr)
      return ValidationError("battle.invalid_outcome", "Consequence references an unknown campaign flag");
    bool found = false;
    for (auto& [id, value] : next.flagValues)
      if (id == consequence.flag.target)
      {
        value = consequence.value;
        found = true;
        break;
      }
    if (!found)
      next.flagValues.emplace_back(consequence.flag.target, consequence.value);
  }
  for (const BattleProgressionGrant& grant : outcome.progression)
  {
    if (!grant.character.Valid() || grant.character.Family().Value() != Content::BattleCharacterFamily ||
        grant.experience < 0)
      return ValidationError("battle.invalid_outcome", "Progression grant is invalid");
    auto entry = std::find_if(next.roster.begin(), next.roster.end(),
                              [&](const auto& candidate) { return candidate.character == grant.character; });
    if (entry == next.roster.end())
    {
      next.roster.push_back(BattleCampaignState::RosterEntry{grant.character, 0, 1, {}});
      entry = std::prev(next.roster.end());
    }
    std::int64_t experience = 0;
    if (!Core::CheckedAddI64(entry->experience, grant.experience, experience))
      return ValidationError("battle.arithmetic_overflow", "Progression experience overflows");
    const std::int64_t oldLevels = entry->experience / profile->progressionXpPerLevel;
    const std::int64_t newLevels = experience / profile->progressionXpPerLevel;
    std::int64_t level = 0;
    if (!Core::CheckedAddI64(entry->level, newLevels - oldLevels, level))
      return ValidationError("battle.arithmetic_overflow", "Progression level overflows");
    if (level < levelAttribute->minimum || level > levelAttribute->maximum)
      return ValidationError("battle.invalid_outcome", "Progression level exceeds authored attribute bounds");
    entry->experience = experience;
    entry->level = level;
  }
  std::sort(next.roster.begin(), next.roster.end(), [](const auto& first, const auto& second)
            { return first.character.Canonical() < second.character.Canonical(); });
  std::sort(next.counterTotals.begin(), next.counterTotals.end(),
            [](const auto& first, const auto& second) { return first.first.Canonical() < second.first.Canonical(); });
  std::sort(next.flagValues.begin(), next.flagValues.end(),
            [](const auto& first, const auto& second) { return first.first.Canonical() < second.first.Canonical(); });
  next.appliedOutcomes.push_back(outcome.battleToken);
  state = std::move(next);
  return Core::Status::Ok();
}

} // namespace CT::Battle
