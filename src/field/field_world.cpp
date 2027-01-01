#include "../simulation/entity_store_access.hpp"

#include <ct/core/ascii.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>
#include <ct/field/field_world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <entt/entt.hpp>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::field
{

namespace
{

using content::ContentId;
using content::ContentLimits;
using content::ContentReference;
using content::FieldActorDefinition;
using content::FieldActorRole;
using content::FieldConnection;
using content::FieldDirection;
using content::FieldMapDefinition;
using content::FieldObjectDefinition;
using content::FieldPlaceDefinition;
using content::FieldWorldDefinition;

inline constexpr std::uint64_t kFieldActorPayloadTag = 0x4649454C44410001ULL;
inline constexpr std::uint64_t kFieldObjectPayloadTag = 0x4649454C44420002ULL;

bool valid_local_token(std::string_view text, const ContentLimits& limits) noexcept
{
  if (text.empty() || text.size() > limits.max_local_name_length || !core::is_ascii_lower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
  {
    const char character = text[index];
    if (!(core::is_ascii_lower(character) || core::is_ascii_digit(character) || character == '_'))
      return false;
  }
  return true;
}

core::Status invalid_identity_error(std::string_view text)
{
  return core::Status::error(core::ErrorCategory::validation, "field.invalid_identity",
                             "Field local identity '" + std::string(text) +
                               "' must be a lowercase token within the configured limit");
}

template <typename Id>
Id restore_id(const std::string& text)
{
  Id out;
  const core::Status status = Id::parse(text, out, ContentLimits{});
  return status ? out : Id{};
}

core::Status validation_error(std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, "field.invalid_snapshot", std::move(message));
}

core::Status unknown_error(std::string_view code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::string(code), std::move(message));
}

core::Status refused_error(std::string_view code, std::string message)
{
  return core::Status::error(core::ErrorCategory::refused, std::string(code), std::move(message));
}

std::int32_t dx_for(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::north:
      return 0;
    case FieldDirection::east:
      return 1;
    case FieldDirection::south:
      return 0;
    case FieldDirection::west:
      return -1;
  }
  return 0;
}

std::int32_t dy_for(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::north:
      return -1;
    case FieldDirection::east:
      return 0;
    case FieldDirection::south:
      return 1;
    case FieldDirection::west:
      return 0;
  }
  return 0;
}

bool valid_direction(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::north:
    case FieldDirection::east:
    case FieldDirection::south:
    case FieldDirection::west:
      return true;
  }
  return false;
}

const FieldMapDefinition* find_map(const FieldWorldDefinition& world, std::string_view name)
{
  for (const FieldMapDefinition& map : world.maps)
    if (map.name == name)
      return &map;
  return nullptr;
}

bool in_bounds(const FieldMapDefinition& map, std::int32_t x, std::int32_t y) noexcept
{
  return x >= 0 && y >= 0 && x < map.width && y < map.height;
}

bool passable_at(const FieldMapDefinition& map, std::int32_t x, std::int32_t y) noexcept
{
  if (!in_bounds(map, x, y))
    return false;
  return content::field_tile_passable(map.rows[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]);
}

struct FieldActorComponent final
{
  std::string name{};
  FieldActorRole role{FieldActorRole::npc};
  bool persistent{false};
  bool has_interaction{false};
  ContentReference interaction{};
  std::uint64_t steps{0};
};

struct FieldPositionComponent final
{
  std::int32_t x{0};
  std::int32_t y{0};
  FieldDirection facing{FieldDirection::south};
};

struct FieldObjectComponent final
{
  std::string name{};
  bool authored_blocking{true};
  bool persistent{false};
  bool has_interaction{false};
  ContentReference interaction{};
};

struct FieldBlockingComponent final
{
  bool solid{true};
};

struct FieldSceneTag final
{
};

struct RetainedObjectState final
{
  bool solid{true};
  bool left_play{false};
};

enum class CommandKind : std::uint8_t
{
  none,
  move,
  handover,
  leave_actor,
  leave_object,
};

struct PendingCommand final
{
  CommandKind kind{CommandKind::none};
  FieldDirection direction{FieldDirection::south};
  FieldPlaceId destination{};
  std::int32_t x{0};
  std::int32_t y{0};
  FieldActorId actor{};
  FieldObjectId object{};
};

struct InteractionObservation final
{
  std::string kind{};
  std::string target{};
  std::uint64_t context{0};
};

} // namespace

/// @cond INTERNAL
struct FieldRuntime::Impl final
{
  const content::ResolvedContent* resolved{nullptr};
  const FieldWorldDefinition* world{nullptr};
  ContentId world_id{};
  sim::Simulation* simulation{nullptr};
  bool initialized{false};

  std::map<std::string, const FieldMapDefinition*> maps{};
  std::map<std::string, const FieldPlaceDefinition*> places{};
  std::map<std::string, const FieldActorDefinition*> actors{};
  std::map<std::string, const FieldObjectDefinition*> objects{};
  const FieldActorDefinition* leader_definition{nullptr};
  std::map<std::string, std::int64_t> actor_payload_values{};
  std::map<std::string, std::int64_t> object_payload_values{};
  std::map<std::int64_t, const FieldActorDefinition*> actor_definition_by_payload{};
  std::map<std::int64_t, const FieldObjectDefinition*> object_definition_by_payload{};

  std::string active_place{};
  const FieldPlaceDefinition* active_place_definition{nullptr};
  const FieldMapDefinition* active_map{nullptr};
  sim::EntityId leader_entity{};
  std::map<std::string, sim::EntityId> active_actors{};
  std::map<std::string, sim::EntityId> active_objects{};
  std::map<std::string, bool> retained_actor_left_play{};
  std::map<std::string, RetainedObjectState> retained_objects{};

  PendingCommand command{};
  std::optional<InteractionObservation> pending_interaction{};
  FieldMoveOutcome last_move{};
  FieldHandoverOutcome last_handover{};
  FieldRemovalOutcome last_removal{};

  Impl() = default;
  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;

  core::Status resolve_entity(const sim::EntityStore& store, sim::EntityId handle, entt::entity& out) const
  {
    return sim::detail::EntityStoreAccess::resolve(store, handle, out);
  }

  const FieldActorDefinition* actor_definition(std::string_view name) const
  {
    const auto iterator = actors.find(std::string(name));
    return iterator == actors.end() ? nullptr : iterator->second;
  }

  const FieldObjectDefinition* object_definition(std::string_view name) const
  {
    const auto iterator = objects.find(std::string(name));
    return iterator == objects.end() ? nullptr : iterator->second;
  }

  core::Status spawn_actor(sim::EntityStore& store, const FieldActorDefinition& definition, std::int32_t x,
                           std::int32_t y, FieldDirection facing, std::uint64_t steps, sim::EntityId& out)
  {
    sim::EntityId handle;
    if (core::Status status = store.create(handle); !status)
      return status;
    const auto payload_iterator = actor_payload_values.find(definition.name);
    if (payload_iterator == actor_payload_values.end())
    {
      (void)store.destroy(handle);
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Field actor payload identity is unavailable");
    }
    if (core::Status status =
          store.set_payload(handle, sim::EntityPayload{kFieldActorPayloadTag, payload_iterator->second});
        !status)
    {
      (void)store.destroy(handle);
      return status;
    }
    entt::entity entity = entt::null;
    if (core::Status status = resolve_entity(store, handle, entity); !status)
    {
      (void)store.destroy(handle);
      return status;
    }
    try
    {
      entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
      FieldActorComponent actor;
      actor.name = definition.name;
      actor.role = definition.role;
      actor.persistent = definition.persistent;
      actor.has_interaction = definition.interaction.has_value();
      if (definition.interaction.has_value())
        actor.interaction = *definition.interaction;
      actor.steps = steps;
      registry.emplace<FieldActorComponent>(entity, std::move(actor));
      registry.emplace<FieldPositionComponent>(entity, FieldPositionComponent{x, y, facing});
      registry.emplace<FieldSceneTag>(entity);
    }
    catch (const std::exception&)
    {
      (void)store.destroy(handle);
      return core::Status::error(core::ErrorCategory::resource_exhausted, "field.allocation_failed",
                                 "Unable to allocate native field actor components");
    }
    out = handle;
    return core::Status::ok();
  }

  core::Status spawn_object(sim::EntityStore& store, const FieldObjectDefinition& definition, bool solid,
                            sim::EntityId& out)
  {
    sim::EntityId handle;
    if (core::Status status = store.create(handle); !status)
      return status;
    const auto payload_iterator = object_payload_values.find(definition.name);
    if (payload_iterator == object_payload_values.end())
    {
      (void)store.destroy(handle);
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Field object payload identity is unavailable");
    }
    if (core::Status status =
          store.set_payload(handle, sim::EntityPayload{kFieldObjectPayloadTag, payload_iterator->second});
        !status)
    {
      (void)store.destroy(handle);
      return status;
    }
    entt::entity entity = entt::null;
    if (core::Status status = resolve_entity(store, handle, entity); !status)
    {
      (void)store.destroy(handle);
      return status;
    }
    try
    {
      entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
      FieldObjectComponent object;
      object.name = definition.name;
      object.authored_blocking = definition.blocking;
      object.persistent = definition.persistent;
      object.has_interaction = definition.interaction.has_value();
      if (definition.interaction.has_value())
        object.interaction = *definition.interaction;
      registry.emplace<FieldObjectComponent>(entity, std::move(object));
      registry.emplace<FieldBlockingComponent>(entity, FieldBlockingComponent{solid});
      registry.emplace<FieldPositionComponent>(
        entity, FieldPositionComponent{definition.x, definition.y, FieldDirection::south});
      registry.emplace<FieldSceneTag>(entity);
    }
    catch (const std::exception&)
    {
      (void)store.destroy(handle);
      return core::Status::error(core::ErrorCategory::resource_exhausted, "field.allocation_failed",
                                 "Unable to allocate native field object components");
    }
    out = handle;
    return core::Status::ok();
  }

  core::Status spawn_scene_contents(sim::EntityStore& store)
  {
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::npc || definition->place != active_place)
        continue;
      if (definition->persistent)
      {
        const auto retained = retained_actor_left_play.find(name);
        if (retained != retained_actor_left_play.end() && retained->second)
          continue;
      }
      sim::EntityId handle;
      if (core::Status status =
            spawn_actor(store, *definition, definition->x, definition->y, definition->facing, 0, handle);
          !status)
        return status;
      active_actors.emplace(name, handle);
    }
    for (const auto& [name, definition] : objects)
    {
      if (definition->place != active_place)
        continue;
      bool solid = definition->blocking;
      if (definition->persistent)
      {
        const auto retained = retained_objects.find(name);
        if (retained == retained_objects.end())
          return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                     "Persistent field object state is unavailable");
        if (retained->second.left_play)
          continue;
        solid = retained->second.solid;
      }
      sim::EntityId handle;
      if (core::Status status = spawn_object(store, *definition, solid, handle); !status)
        return status;
      active_objects.emplace(name, handle);
    }
    return core::Status::ok();
  }

  std::optional<entt::entity> actor_at(entt::registry& registry, std::int32_t x, std::int32_t y) const
  {
    auto view = registry.view<FieldActorComponent, FieldPositionComponent, FieldSceneTag>();
    for (const entt::entity entity : view)
    {
      const FieldPositionComponent& position = view.get<FieldPositionComponent>(entity);
      if (position.x == x && position.y == y)
        return entity;
    }
    return std::nullopt;
  }

  std::optional<std::string> solid_object_at(entt::registry& registry, std::int32_t x, std::int32_t y) const
  {
    auto view = registry.view<FieldObjectComponent, FieldBlockingComponent, FieldPositionComponent, FieldSceneTag>();
    for (const entt::entity entity : view)
    {
      const FieldPositionComponent& position = view.get<FieldPositionComponent>(entity);
      const FieldBlockingComponent& blocking = view.get<FieldBlockingComponent>(entity);
      if (blocking.solid && position.x == x && position.y == y)
        return view.get<FieldObjectComponent>(entity).name;
    }
    return std::nullopt;
  }

  const FieldConnection* connection_from(const FieldPlaceDefinition& place, std::int32_t x, std::int32_t y) const
  {
    for (const FieldConnection& connection : place.connections)
      if (connection.from_x == x && connection.from_y == y)
        return &connection;
    return nullptr;
  }

  std::string arrival_block_reason(std::string_view place_name, std::int32_t x, std::int32_t y) const
  {
    const auto place_iterator = places.find(std::string(place_name));
    if (place_iterator == places.end())
      return "blocked_boundary";
    const FieldPlaceDefinition& place = *place_iterator->second;
    const FieldMapDefinition* map = find_map(*world, place.map);
    if (map == nullptr || !in_bounds(*map, x, y))
      return "blocked_boundary";
    if (!passable_at(*map, x, y))
      return "blocked_tile";
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::npc || definition->place != place.name)
        continue;
      if (definition->persistent)
      {
        const auto retained = retained_actor_left_play.find(name);
        if (retained != retained_actor_left_play.end() && retained->second)
          continue;
      }
      if (definition->x == x && definition->y == y)
        return "blocked_actor";
    }
    for (const auto& [name, definition] : objects)
    {
      if (definition->place != place.name)
        continue;
      bool solid = definition->blocking;
      if (definition->persistent)
      {
        const auto retained = retained_objects.find(name);
        if (retained == retained_objects.end())
          return "blocked_object";
        if (retained->second.left_play)
          continue;
        solid = retained->second.solid;
      }
      if (solid && definition->x == x && definition->y == y)
        return "blocked_object";
    }
    return {};
  }

  core::Status leader_state(std::int32_t& x, std::int32_t& y, FieldDirection& facing, std::uint64_t& steps) const
  {
    if (!initialized)
      return refused_error("field.uninitialized", "Field runtime has no populated scene");
    const sim::EntityStore& store = simulation->entities();
    if (!store.is_alive(leader_entity))
      return core::Status::error(core::ErrorCategory::validation, "field.leader_unavailable",
                                 "Field leader entity is not live");
    entt::entity entity = entt::null;
    if (core::Status status = resolve_entity(store, leader_entity, entity); !status)
      return status;
    const entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
    if (!registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Field leader entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    x = position.x;
    y = position.y;
    facing = position.facing;
    steps = actor.steps;
    return core::Status::ok();
  }

  core::Status destroy_scene_entities(sim::EntityStore& store)
  {
    if (store.is_alive(leader_entity))
    {
      if (core::Status status = store.destroy(leader_entity); !status)
        return status;
    }
    leader_entity = sim::EntityId{};
    for (const auto& [name, handle] : active_actors)
    {
      (void)name;
      if (store.is_alive(handle))
      {
        if (core::Status status = store.destroy(handle); !status)
          return status;
      }
    }
    active_actors.clear();
    for (const auto& [name, handle] : active_objects)
    {
      (void)name;
      if (store.is_alive(handle))
      {
        if (core::Status status = store.destroy(handle); !status)
          return status;
      }
    }
    active_objects.clear();
    return core::Status::ok();
  }

  core::Status perform_handover(sim::EntityStore& store, std::string_view destination, std::int32_t x, std::int32_t y,
                                FieldDirection facing, std::uint64_t steps, sim::SimulationContext* context)
  {
    const std::string source = active_place;
    if (core::Status status = destroy_scene_entities(store); !status)
      return status;
    const auto place_iterator = places.find(std::string(destination));
    if (place_iterator == places.end())
      return core::Status::error(core::ErrorCategory::validation, "field.unknown_place",
                                 "Field handover destination place is unknown");
    active_place = place_iterator->first;
    active_place_definition = place_iterator->second;
    active_map = find_map(*world, active_place_definition->map);
    if (active_map == nullptr)
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Field handover destination map is unavailable");
    if (core::Status status = spawn_actor(store, *leader_definition, x, y, facing, steps, leader_entity); !status)
      return status;
    if (core::Status status = spawn_scene_contents(store); !status)
      return status;
    if (context != nullptr && context->tracing_enabled())
    {
      std::string label = "field_handover:";
      label += source;
      label += "->";
      label += active_place;
      label.push_back('@');
      label += std::to_string(x);
      label.push_back(',');
      label += std::to_string(y);
      context->observe(label, static_cast<std::int64_t>(steps));
    }
    return core::Status::ok();
  }

  void record_move_trace(sim::SimulationContext& context, FieldDirection direction, std::int32_t tx, std::int32_t ty,
                         const FieldMoveOutcome& outcome) const
  {
    if (!context.tracing_enabled())
      return;
    std::string request = "field_move_request:";
    request += content::to_string(direction);
    context.observe(request, static_cast<std::int64_t>(context.tick_index()));
    std::string result = "field_move_result:";
    result += content::to_string(direction);
    result.push_back(':');
    result += outcome.reason;
    result.push_back(':');
    result += std::to_string(tx);
    result.push_back(',');
    result += std::to_string(ty);
    context.observe(result, outcome.moved ? 1 : 0);
    if (!outcome.moved)
    {
      std::string passability = "field_passability:";
      passability += outcome.reason;
      context.observe(passability, 0);
    }
  }

  core::Status execute_move(const PendingCommand& pending_command, sim::SimulationContext& context)
  {
    FieldMoveOutcome outcome;
    sim::EntityStore& store = context.entities();
    if (!initialized || !store.is_alive(leader_entity) || active_place_definition == nullptr || active_map == nullptr)
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Field leader scene is unavailable");
    entt::entity leader = entt::null;
    if (core::Status status = resolve_entity(store, leader_entity, leader); !status)
      return status;
    entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
    FieldPositionComponent& position = registry.get<FieldPositionComponent>(leader);
    FieldActorComponent& actor = registry.get<FieldActorComponent>(leader);
    const std::int32_t tx = position.x + dx_for(pending_command.direction);
    const std::int32_t ty = position.y + dy_for(pending_command.direction);
    std::string reason;
    if (!in_bounds(*active_map, tx, ty))
    {
      reason = "blocked_boundary";
    }
    else if (!passable_at(*active_map, tx, ty))
    {
      reason = "blocked_tile";
    }
    else if (actor_at(registry, tx, ty).has_value())
    {
      reason = "blocked_actor";
    }
    else if (solid_object_at(registry, tx, ty).has_value())
    {
      reason = "blocked_object";
    }
    else
    {
      const FieldConnection* connection = connection_from(*active_place_definition, tx, ty);
      if (connection != nullptr)
      {
        const std::string blocked = arrival_block_reason(connection->target_place, connection->to_x, connection->to_y);
        if (!blocked.empty())
        {
          reason = blocked;
        }
        else
        {
          const FieldDirection facing = pending_command.direction;
          const std::uint64_t steps = actor.steps + 1u;
          if (core::Status status = perform_handover(store, connection->target_place, connection->to_x,
                                                     connection->to_y, facing, steps, &context);
              !status)
            return status;
          outcome.moved = true;
          outcome.transitioned = true;
          outcome.reason = "transitioned";
          outcome.place = restore_id<FieldPlaceId>(active_place);
          outcome.x = connection->to_x;
          outcome.y = connection->to_y;
          outcome.facing = facing;
          outcome.steps = steps;
          last_move = outcome;
          record_move_trace(context, pending_command.direction, tx, ty, outcome);
          return core::Status::ok();
        }
      }
      else
      {
        position.x = tx;
        position.y = ty;
        position.facing = pending_command.direction;
        ++actor.steps;
        outcome.moved = true;
        outcome.reason = "moved";
      }
    }
    if (!outcome.moved)
      outcome.reason = reason;
    outcome.x = position.x;
    outcome.y = position.y;
    outcome.facing = position.facing;
    outcome.steps = actor.steps;
    outcome.place = restore_id<FieldPlaceId>(active_place);
    last_move = outcome;
    record_move_trace(context, pending_command.direction, tx, ty, outcome);
    return core::Status::ok();
  }

  core::Status execute_handover(const PendingCommand& pending_command, sim::SimulationContext& context)
  {
    sim::EntityStore& store = context.entities();
    FieldHandoverOutcome outcome;
    outcome.source = restore_id<FieldPlaceId>(active_place);
    outcome.destination = pending_command.destination;
    outcome.x = pending_command.x;
    outcome.y = pending_command.y;
    std::int32_t leader_x = 0;
    std::int32_t leader_y = 0;
    FieldDirection facing = FieldDirection::south;
    std::uint64_t steps = 0;
    if (core::Status status = leader_state(leader_x, leader_y, facing, steps); !status)
      return status;
    const std::string blocked =
      arrival_block_reason(pending_command.destination.value(), pending_command.x, pending_command.y);
    if (!blocked.empty())
    {
      outcome.transitioned = false;
      outcome.reason = blocked;
      last_handover = outcome;
      if (context.tracing_enabled())
      {
        std::string label = "field_handover_refused:";
        label += pending_command.destination.value();
        label.push_back(':');
        label += blocked;
        context.observe(label, 0);
      }
      return core::Status::ok();
    }
    if (core::Status status = perform_handover(store, pending_command.destination.value(), pending_command.x,
                                               pending_command.y, facing, steps, &context);
        !status)
      return status;
    outcome.transitioned = true;
    outcome.reason = "handover";
    last_handover = outcome;
    return core::Status::ok();
  }

  core::Status execute_leave_actor(const PendingCommand& pending_command, sim::SimulationContext& context)
  {
    sim::EntityStore& store = context.entities();
    FieldRemovalOutcome outcome;
    const std::string name = pending_command.actor.value();
    const auto iterator = active_actors.find(name);
    if (iterator == active_actors.end() || !store.is_alive(iterator->second))
    {
      outcome.removed = false;
      outcome.reason = "not_present";
      last_removal = outcome;
      return core::Status::ok();
    }
    const sim::EntityId handle = iterator->second;
    if (core::Status status = store.destroy(handle); !status)
      return status;
    active_actors.erase(iterator);
    const FieldActorDefinition* definition = actor_definition(name);
    if (definition != nullptr && definition->persistent)
      retained_actor_left_play[name] = true;
    outcome.removed = true;
    outcome.reason = "removed";
    last_removal = outcome;
    if (context.tracing_enabled())
    {
      std::string label = "field_leave_play:actor:";
      label += name;
      context.observe(label, 1);
    }
    return core::Status::ok();
  }

  core::Status execute_leave_object(const PendingCommand& pending_command, sim::SimulationContext& context)
  {
    sim::EntityStore& store = context.entities();
    FieldRemovalOutcome outcome;
    const std::string name = pending_command.object.value();
    const auto iterator = active_objects.find(name);
    if (iterator == active_objects.end() || !store.is_alive(iterator->second))
    {
      outcome.removed = false;
      outcome.reason = "not_present";
      last_removal = outcome;
      return core::Status::ok();
    }
    const sim::EntityId handle = iterator->second;
    if (core::Status status = store.destroy(handle); !status)
      return status;
    active_objects.erase(iterator);
    const FieldObjectDefinition* definition = object_definition(name);
    if (definition != nullptr && definition->persistent)
    {
      RetainedObjectState& retained = retained_objects[name];
      retained.left_play = true;
    }
    outcome.removed = true;
    outcome.reason = "removed";
    last_removal = outcome;
    if (context.tracing_enabled())
    {
      std::string label = "field_leave_play:object:";
      label += name;
      context.observe(label, 1);
    }
    return core::Status::ok();
  }

  core::Status run_system(sim::SimulationContext& context)
  {
    if (pending_interaction.has_value())
    {
      if (context.tracing_enabled())
      {
        std::string label = "field_interaction:";
        label += pending_interaction->kind;
        label.push_back(':');
        label += pending_interaction->target;
        context.observe(label, static_cast<std::int64_t>(pending_interaction->context));
      }
      pending_interaction.reset();
    }
    if (command.kind == CommandKind::none)
      return core::Status::ok();
    const PendingCommand pending_command = command;
    command = PendingCommand{};
    switch (pending_command.kind)
    {
      case CommandKind::none:
        return core::Status::ok();
      case CommandKind::move:
        return execute_move(pending_command, context);
      case CommandKind::handover:
        return execute_handover(pending_command, context);
      case CommandKind::leave_actor:
        return execute_leave_actor(pending_command, context);
      case CommandKind::leave_object:
        return execute_leave_object(pending_command, context);
    }
    return core::Status::ok();
  }

  core::Status find_active_actor_entity(std::string_view name, sim::EntityId& out) const
  {
    const sim::EntityStore& store = simulation->entities();
    if (!initialized)
      return refused_error("field.uninitialized", "Field runtime has no populated scene");
    if (leader_definition != nullptr && leader_definition->name == name)
    {
      if (!store.is_alive(leader_entity))
        return unknown_error("field.actor_not_present", "Field leader is not live");
      out = leader_entity;
      return core::Status::ok();
    }
    const auto iterator = active_actors.find(std::string(name));
    if (iterator == active_actors.end() || !store.is_alive(iterator->second))
      return unknown_error("field.actor_not_present", "Field actor is not active in the current scene");
    out = iterator->second;
    return core::Status::ok();
  }

  core::Status find_active_object_entity(std::string_view name, sim::EntityId& out) const
  {
    const sim::EntityStore& store = simulation->entities();
    if (!initialized)
      return refused_error("field.uninitialized", "Field runtime has no populated scene");
    const auto iterator = active_objects.find(std::string(name));
    if (iterator == active_objects.end() || !store.is_alive(iterator->second))
      return unknown_error("field.object_not_present", "Field object is not active in the current scene");
    out = iterator->second;
    return core::Status::ok();
  }

  core::Status validate_snapshot_content(const FieldSnapshot& snapshot) const
  {
    if (snapshot.version != kFieldSnapshotVersion)
      return validation_error("Field snapshot version is not supported");
    if (!snapshot.place.valid() || places.find(snapshot.place.value()) == places.end())
      return validation_error("Field snapshot place identity is unknown");
    const auto place_iterator = places.find(snapshot.place.value());
    const FieldPlaceDefinition& place = *place_iterator->second;
    const FieldMapDefinition* map = find_map(*world, place.map);
    if (map == nullptr)
      return validation_error("Field snapshot place map is unavailable");
    if (!valid_direction(snapshot.leader.facing))
      return validation_error("Field snapshot leader facing direction is invalid");
    if (!in_bounds(*map, snapshot.leader.x, snapshot.leader.y) ||
        !passable_at(*map, snapshot.leader.x, snapshot.leader.y))
    {
      return validation_error("Field snapshot leader position is not a passable map cell");
    }
    std::set<std::pair<std::int32_t, std::int32_t>> occupied;
    occupied.emplace(snapshot.leader.x, snapshot.leader.y);

    std::set<std::string> expected_persistent_actors;
    for (const auto& [name, definition] : actors)
      if (definition->role == FieldActorRole::npc && definition->persistent)
        expected_persistent_actors.insert(name);
    if (snapshot.persistent_actors.size() != expected_persistent_actors.size())
      return validation_error("Field snapshot persistent actor records are incomplete");
    for (std::size_t index = 0; index < snapshot.persistent_actors.size(); ++index)
    {
      const FieldPersistentActorSnapshot& record = snapshot.persistent_actors[index];
      if (!record.id.valid() || actor_definition(record.id.value()) == nullptr)
        return validation_error("Field snapshot persistent actor identity is unknown");
      const FieldActorDefinition* definition = actor_definition(record.id.value());
      if (definition->role != FieldActorRole::npc || !definition->persistent)
        return validation_error("Field snapshot persistent actor record does not match a persistent actor");
      if (index > 0u && !(snapshot.persistent_actors[index - 1u].id < record.id))
        return validation_error("Field snapshot persistent actor records are not in canonical order");
      if (expected_persistent_actors.find(record.id.value()) == expected_persistent_actors.end())
        return validation_error("Field snapshot persistent actor record is unexpected");
    }

    std::set<std::string> expected_persistent_objects;
    for (const auto& [name, definition] : objects)
      if (definition->persistent)
        expected_persistent_objects.insert(name);
    if (snapshot.persistent_objects.size() != expected_persistent_objects.size())
      return validation_error("Field snapshot persistent object records are incomplete");
    for (std::size_t index = 0; index < snapshot.persistent_objects.size(); ++index)
    {
      const FieldPersistentObjectSnapshot& record = snapshot.persistent_objects[index];
      if (!record.id.valid() || object_definition(record.id.value()) == nullptr)
        return validation_error("Field snapshot persistent object identity is unknown");
      const FieldObjectDefinition* definition = object_definition(record.id.value());
      if (!definition->persistent)
        return validation_error("Field snapshot persistent object record does not match a persistent object");
      if (index > 0u && !(snapshot.persistent_objects[index - 1u].id < record.id))
        return validation_error("Field snapshot persistent object records are not in canonical order");
      if (expected_persistent_objects.find(record.id.value()) == expected_persistent_objects.end())
        return validation_error("Field snapshot persistent object record is unexpected");
    }

    std::set<std::string> active_actor_names;
    for (std::size_t index = 0; index < snapshot.actors.size(); ++index)
    {
      const FieldActorSnapshot& record = snapshot.actors[index];
      if (!record.id.valid())
        return validation_error("Field snapshot actor identity is invalid");
      const FieldActorDefinition* definition = actor_definition(record.id.value());
      if (definition == nullptr || definition->role != FieldActorRole::npc || definition->place != place.name)
        return validation_error("Field snapshot actor does not belong to the active place");
      if (!active_actor_names.insert(record.id.value()).second)
        return validation_error("Field snapshot actor is duplicated");
      if (index > 0u && !(snapshot.actors[index - 1u].id < record.id))
        return validation_error("Field snapshot actors are not in canonical order");
      if (definition->persistent)
      {
        for (const FieldPersistentActorSnapshot& retained : snapshot.persistent_actors)
          if (retained.id == record.id && retained.left_play)
            return validation_error("Field snapshot contains a persistent actor that already left play");
      }
      if (!valid_direction(record.facing))
        return validation_error("Field snapshot actor facing direction is invalid");
      if (!in_bounds(*map, record.x, record.y) || !passable_at(*map, record.x, record.y))
        return validation_error("Field snapshot actor position is not a passable map cell");
      if (!occupied.emplace(record.x, record.y).second)
        return validation_error("Field snapshot actor position overlaps another placement");
    }
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::npc || definition->place != place.name || !definition->persistent)
        continue;
      bool left_play = false;
      for (const FieldPersistentActorSnapshot& retained : snapshot.persistent_actors)
        if (retained.id.value() == name)
          left_play = retained.left_play;
      const bool present = active_actor_names.find(name) != active_actor_names.end();
      if (!left_play && !present)
        return validation_error("Field snapshot omits an active persistent actor");
    }

    std::set<std::string> active_object_names;
    for (std::size_t index = 0; index < snapshot.objects.size(); ++index)
    {
      const FieldObjectSnapshot& record = snapshot.objects[index];
      if (!record.id.valid())
        return validation_error("Field snapshot object identity is invalid");
      const FieldObjectDefinition* definition = object_definition(record.id.value());
      if (definition == nullptr || definition->place != place.name)
        return validation_error("Field snapshot object does not belong to the active place");
      if (!active_object_names.insert(record.id.value()).second)
        return validation_error("Field snapshot object is duplicated");
      if (index > 0u && !(snapshot.objects[index - 1u].id < record.id))
        return validation_error("Field snapshot objects are not in canonical order");
      if (!in_bounds(*map, record.x, record.y) || !passable_at(*map, record.x, record.y))
        return validation_error("Field snapshot object position is not a passable map cell");
      if (!occupied.emplace(record.x, record.y).second)
        return validation_error("Field snapshot object position overlaps another placement");
      if (definition->persistent)
      {
        for (const FieldPersistentObjectSnapshot& retained : snapshot.persistent_objects)
        {
          if (retained.id != record.id)
            continue;
          if (retained.left_play)
            return validation_error("Field snapshot contains a persistent object that already left play");
          if (retained.solid != record.solid)
            return validation_error("Field snapshot object solid state disagrees with retained state");
        }
      }
    }
    for (const auto& [name, definition] : objects)
    {
      if (definition->place != place.name || !definition->persistent)
        continue;
      bool left_play = false;
      for (const FieldPersistentObjectSnapshot& retained : snapshot.persistent_objects)
        if (retained.id.value() == name)
          left_play = retained.left_play;
      const bool present = active_object_names.find(name) != active_object_names.end();
      if (!left_play && !present)
        return validation_error("Field snapshot omits an active persistent object");
    }
    return core::Status::ok();
  }

  core::Status validate_restored_entity(sim::EntityStore& store, sim::EntityId& handle, std::uint64_t expected_tag,
                                        std::int64_t expected_value) const
  {
    if (!store.is_alive(handle))
      return validation_error("Field snapshot entity handle is stale or missing");
    sim::EntityPayload payload;
    if (core::Status status = store.get_payload(handle, payload); !status)
      return status;
    if (payload.tag != expected_tag || payload.value != expected_value)
      return validation_error("Field snapshot entity payload does not match its semantic identity");
    return core::Status::ok();
  }

  core::Status restore_snapshot_content(const FieldSnapshot& snapshot)
  {
    sim::EntityStore& store = sim::detail::SimulationAccess::entities(*simulation);
    const auto actor_payload = [this](const std::string& name) -> std::optional<std::int64_t>
    {
      const auto iterator = actor_payload_values.find(name);
      if (iterator == actor_payload_values.end())
        return std::nullopt;
      return iterator->second;
    };
    const auto object_payload = [this](const std::string& name) -> std::optional<std::int64_t>
    {
      const auto iterator = object_payload_values.find(name);
      if (iterator == object_payload_values.end())
        return std::nullopt;
      return iterator->second;
    };

    std::map<std::int64_t, sim::EntityId> actor_entities_by_payload;
    std::map<std::int64_t, sim::EntityId> object_entities_by_payload;
    for (const sim::EntityId handle : store.alive_entities())
    {
      if (!store.has_payload(handle))
        continue;
      sim::EntityPayload payload;
      if (core::Status status = store.get_payload(handle, payload); !status)
        return status;
      if (payload.tag == kFieldActorPayloadTag)
      {
        if (!actor_entities_by_payload.emplace(payload.value, handle).second)
          return validation_error("Field entity store contains duplicate actor payloads");
      }
      else if (payload.tag == kFieldObjectPayloadTag)
      {
        if (!object_entities_by_payload.emplace(payload.value, handle).second)
          return validation_error("Field entity store contains duplicate object payloads");
      }
    }

    std::map<std::string, sim::EntityId> new_actor_entities;
    std::map<std::string, sim::EntityId> new_object_entities;
    sim::EntityId new_leader_entity;
    const auto leader_payload = actor_payload(leader_definition->name);
    if (!leader_payload.has_value())
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Leader payload identity is unavailable");
    const auto leader_iterator = actor_entities_by_payload.find(*leader_payload);
    if (leader_iterator == actor_entities_by_payload.end())
      return validation_error("Field entity store is missing the leader entity");
    new_leader_entity = leader_iterator->second;

    for (const FieldActorSnapshot& record : snapshot.actors)
    {
      const FieldActorDefinition* definition = actor_definition(record.id.value());
      const auto payload = actor_payload(record.id.value());
      if (definition == nullptr || !payload.has_value())
        return validation_error("Field snapshot actor payload identity is unavailable");
      const auto iterator = actor_entities_by_payload.find(*payload);
      if (iterator == actor_entities_by_payload.end())
        return validation_error("Field entity store is missing a snapshot actor");
      new_actor_entities.emplace(record.id.value(), iterator->second);
    }
    for (const FieldObjectSnapshot& record : snapshot.objects)
    {
      const FieldObjectDefinition* definition = object_definition(record.id.value());
      const auto payload = object_payload(record.id.value());
      if (definition == nullptr || !payload.has_value())
        return validation_error("Field snapshot object payload identity is unavailable");
      const auto iterator = object_entities_by_payload.find(*payload);
      if (iterator == object_entities_by_payload.end())
        return validation_error("Field entity store is missing a snapshot object");
      new_object_entities.emplace(record.id.value(), iterator->second);
    }
    if (actor_entities_by_payload.size() != new_actor_entities.size() + 1u ||
        object_entities_by_payload.size() != new_object_entities.size())
      return validation_error("Field entity store contains unexpected field entities");

    try
    {
      entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
      for (const FieldActorSnapshot& record : snapshot.actors)
      {
        const FieldActorDefinition* definition = actor_definition(record.id.value());
        sim::EntityId handle = new_actor_entities.at(record.id.value());
        entt::entity entity = entt::null;
        if (core::Status status = resolve_entity(store, handle, entity); !status)
          return status;
        FieldActorComponent actor;
        actor.name = definition->name;
        actor.role = definition->role;
        actor.persistent = definition->persistent;
        actor.has_interaction = definition->interaction.has_value();
        if (definition->interaction.has_value())
          actor.interaction = *definition->interaction;
        actor.steps = record.steps;
        registry.emplace<FieldActorComponent>(entity, std::move(actor));
        registry.emplace<FieldPositionComponent>(entity, FieldPositionComponent{record.x, record.y, record.facing});
        registry.emplace<FieldSceneTag>(entity);
      }
      {
        entt::entity entity = entt::null;
        if (core::Status status = resolve_entity(store, new_leader_entity, entity); !status)
          return status;
        FieldActorComponent actor;
        actor.name = leader_definition->name;
        actor.role = leader_definition->role;
        actor.persistent = leader_definition->persistent;
        actor.has_interaction = leader_definition->interaction.has_value();
        if (leader_definition->interaction.has_value())
          actor.interaction = *leader_definition->interaction;
        actor.steps = snapshot.leader.steps;
        registry.emplace<FieldActorComponent>(entity, std::move(actor));
        registry.emplace<FieldPositionComponent>(
          entity, FieldPositionComponent{snapshot.leader.x, snapshot.leader.y, snapshot.leader.facing});
        registry.emplace<FieldSceneTag>(entity);
      }
      for (const FieldObjectSnapshot& record : snapshot.objects)
      {
        const FieldObjectDefinition* definition = object_definition(record.id.value());
        sim::EntityId handle = new_object_entities.at(record.id.value());
        entt::entity entity = entt::null;
        if (core::Status status = resolve_entity(store, handle, entity); !status)
          return status;
        FieldObjectComponent object;
        object.name = definition->name;
        object.authored_blocking = definition->blocking;
        object.persistent = definition->persistent;
        object.has_interaction = definition->interaction.has_value();
        if (definition->interaction.has_value())
          object.interaction = *definition->interaction;
        registry.emplace<FieldObjectComponent>(entity, std::move(object));
        registry.emplace<FieldBlockingComponent>(entity, FieldBlockingComponent{record.solid});
        registry.emplace<FieldPositionComponent>(entity,
                                                 FieldPositionComponent{record.x, record.y, FieldDirection::south});
        registry.emplace<FieldSceneTag>(entity);
      }
    }
    catch (const std::exception&)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "field.allocation_failed",
                                 "Unable to allocate native field components during restore");
    }

    active_place = snapshot.place.value();
    const auto place_iterator = places.find(active_place);
    if (place_iterator == places.end())
      return validation_error("Field snapshot place identity is unknown");
    active_place_definition = place_iterator->second;
    active_map = find_map(*world, active_place_definition->map);
    if (active_map == nullptr)
      return validation_error("Field snapshot place map is unavailable");
    leader_entity = new_leader_entity;
    active_actors = std::move(new_actor_entities);
    active_objects = std::move(new_object_entities);
    retained_actor_left_play.clear();
    for (const auto& [name, definition] : actors)
      if (definition->role == FieldActorRole::npc && definition->persistent)
        retained_actor_left_play.emplace(name, false);
    for (const FieldPersistentActorSnapshot& record : snapshot.persistent_actors)
      retained_actor_left_play[record.id.value()] = record.left_play;
    retained_objects.clear();
    for (const auto& [name, definition] : objects)
      if (definition->persistent)
        retained_objects.emplace(name, RetainedObjectState{definition->blocking, false});
    for (const FieldPersistentObjectSnapshot& record : snapshot.persistent_objects)
      retained_objects[record.id.value()] = RetainedObjectState{record.solid, record.left_play};
    initialized = true;
    command = PendingCommand{};
    pending_interaction.reset();
    return core::Status::ok();
  }
};
/// @endcond

core::Status FieldPlaceId::parse(std::string_view text, FieldPlaceId& out, const ContentLimits& limits)
{
  if (!valid_local_token(text, limits))
    return invalid_identity_error(text);
  out = FieldPlaceId(std::string(text));
  return core::Status::ok();
}

core::Status FieldMapId::parse(std::string_view text, FieldMapId& out, const ContentLimits& limits)
{
  if (!valid_local_token(text, limits))
    return invalid_identity_error(text);
  out = FieldMapId(std::string(text));
  return core::Status::ok();
}

core::Status FieldActorId::parse(std::string_view text, FieldActorId& out, const ContentLimits& limits)
{
  if (!valid_local_token(text, limits))
    return invalid_identity_error(text);
  out = FieldActorId(std::string(text));
  return core::Status::ok();
}

core::Status FieldObjectId::parse(std::string_view text, FieldObjectId& out, const ContentLimits& limits)
{
  if (!valid_local_token(text, limits))
    return invalid_identity_error(text);
  out = FieldObjectId(std::string(text));
  return core::Status::ok();
}

FieldRuntime::FieldRuntime(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

FieldRuntime::~FieldRuntime() = default;

core::Status FieldRuntime::create(const content::ResolvedContent& resolved, const ContentId& world_id,
                                  sim::Simulation& simulation, std::unique_ptr<FieldRuntime>& out)
{
  if (!world_id.valid() || world_id.family().value() != content::kFieldWorldFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "field.invalid_identity",
                               "Field world identity must use family '" + std::string(content::kFieldWorldFamily) +
                                 "'");
  }
  const content::ContentDefinition* definition = resolved.find(world_id);
  const auto* world = definition == nullptr ? nullptr : std::get_if<FieldWorldDefinition>(definition);
  if (world == nullptr)
  {
    return core::Status::error(core::ErrorCategory::validation, "field.missing_world",
                               "Resolved content has no active field world '" + world_id.canonical() + "'");
  }
  auto impl = std::make_unique<Impl>();
  impl->resolved = &resolved;
  impl->world = world;
  impl->world_id = world_id;
  impl->simulation = &simulation;
  for (const FieldMapDefinition& map : world->maps)
    impl->maps.emplace(map.name, &map);
  for (const FieldPlaceDefinition& place : world->places)
    impl->places.emplace(place.name, &place);
  for (const FieldActorDefinition& actor : world->actors)
    if (!impl->actors.emplace(actor.name, &actor).second)
      return core::Status::error(core::ErrorCategory::validation, "field.invalid_world",
                                 "Field actor '" + actor.name + "' is duplicated");
  for (const FieldObjectDefinition& object : world->objects)
    if (!impl->objects.emplace(object.name, &object).second)
      return core::Status::error(core::ErrorCategory::validation, "field.invalid_world",
                                 "Field object '" + object.name + "' is duplicated");
  const auto leader_iterator = impl->actors.find(world->leader);
  if (leader_iterator == impl->actors.end() || leader_iterator->second->role != FieldActorRole::leader)
    return core::Status::error(core::ErrorCategory::validation, "field.invalid_world",
                               "Field world leader definition is missing");
  impl->leader_definition = leader_iterator->second;
  std::int64_t next_index = 1;
  for (const auto& [name, actor] : impl->actors)
  {
    (void)actor;
    impl->actor_payload_values.emplace(name, next_index);
    impl->actor_definition_by_payload.emplace(next_index, impl->actors.at(name));
    ++next_index;
  }
  next_index = 1;
  for (const auto& [name, object] : impl->objects)
  {
    (void)object;
    impl->object_payload_values.emplace(name, next_index);
    impl->object_definition_by_payload.emplace(next_index, impl->objects.at(name));
    ++next_index;
  }
  for (const auto& [name, actor] : impl->actors)
  {
    if (actor->interaction.has_value())
    {
      const content::ContentDefinition* event_definition = resolved.find(actor->interaction->target);
      const auto* event =
        event_definition == nullptr ? nullptr : std::get_if<content::EventDefinition>(event_definition);
      if (event == nullptr || event->context != content::EventContextKind::actor)
      {
        return core::Status::error(core::ErrorCategory::validation, "field.invalid_interaction",
                                   "Field actor '" + name +
                                     "' interaction must reference an active actor-scoped event definition");
      }
    }
    if (actor->role == FieldActorRole::npc && actor->persistent)
      impl->retained_actor_left_play.emplace(name, false);
  }
  for (const auto& [name, object] : impl->objects)
  {
    if (object->interaction.has_value())
    {
      const content::ContentDefinition* event_definition = resolved.find(object->interaction->target);
      const auto* event =
        event_definition == nullptr ? nullptr : std::get_if<content::EventDefinition>(event_definition);
      if (event == nullptr || event->context != content::EventContextKind::actor)
      {
        return core::Status::error(core::ErrorCategory::validation, "field.invalid_interaction",
                                   "Field object '" + name +
                                     "' interaction must reference an active actor-scoped event definition");
      }
    }
    if (object->persistent)
      impl->retained_objects.emplace(name, RetainedObjectState{object->blocking, false});
  }
  Impl* raw_impl = impl.get();
  if (core::Status status = simulation.register_system(sim::SimulationPhase::simulate, "field-runtime",
                                                       [raw_impl](sim::SimulationContext& context)
                                                       { return raw_impl->run_system(context); });
      !status)
    return status;
  out = std::unique_ptr<FieldRuntime>(new FieldRuntime(std::move(impl)));
  return core::Status::ok();
}

core::Status FieldRuntime::populate_initial_scene()
{
  if (impl_->initialized)
    return refused_error("field.already_initialized", "Field runtime scene is already populated");
  if (impl_->leader_definition == nullptr)
    return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                               "Field world leader definition is unavailable");
  const FieldPlaceDefinition* place = nullptr;
  const auto place_iterator = impl_->places.find(impl_->world->start_place);
  if (place_iterator != impl_->places.end())
    place = place_iterator->second;
  if (place == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "field.invalid_world",
                               "Field world start place is unavailable");
  impl_->active_place = impl_->world->start_place;
  impl_->active_place_definition = place;
  impl_->active_map = find_map(*impl_->world, place->map);
  if (impl_->active_map == nullptr)
    return core::Status::error(core::ErrorCategory::validation, "field.invalid_world",
                               "Field world start place map is unavailable");
  sim::EntityStore& store = sim::detail::SimulationAccess::entities(*impl_->simulation);
  if (core::Status status =
        impl_->spawn_actor(store, *impl_->leader_definition, impl_->world->start_x, impl_->world->start_y,
                           impl_->leader_definition->facing, 0, impl_->leader_entity);
      !status)
    return status;
  if (core::Status status = impl_->spawn_scene_contents(store); !status)
    return status;
  impl_->initialized = true;
  return core::Status::ok();
}

bool FieldRuntime::initialized() const noexcept
{
  return impl_->initialized;
}

const ContentId& FieldRuntime::world_id() const noexcept
{
  return impl_->world_id;
}

core::Status FieldRuntime::prepare_move(FieldDirection direction)
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  if (!valid_direction(direction))
  {
    return core::Status::error(core::ErrorCategory::validation, "field.invalid_direction",
                               "Field movement direction is invalid");
  }
  if (impl_->command.kind != CommandKind::none)
    return refused_error("field.command_pending", "A field command is already pending for the next tick");
  impl_->last_move = FieldMoveOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::move;
  impl_->command.direction = direction;
  return core::Status::ok();
}

core::Status FieldRuntime::prepare_handover(const FieldPlaceId& destination, std::int32_t x, std::int32_t y)
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::none)
    return refused_error("field.command_pending", "A field command is already pending for the next tick");
  if (!destination.valid() || impl_->places.find(destination.value()) == impl_->places.end())
    return unknown_error("field.unknown_place", "Field handover destination place is unknown");
  if (destination.value() == impl_->active_place)
    return refused_error("field.handover_same_place", "Field handover destination must differ from the active place");
  impl_->last_handover = FieldHandoverOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::handover;
  impl_->command.destination = destination;
  impl_->command.x = x;
  impl_->command.y = y;
  return core::Status::ok();
}

core::Status FieldRuntime::prepare_leave_actor(const FieldActorId& actor)
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::none)
    return refused_error("field.command_pending", "A field command is already pending for the next tick");
  if (!actor.valid())
    return unknown_error("field.invalid_identity", "Field actor identity is invalid");
  if (impl_->leader_definition != nullptr && actor.value() == impl_->leader_definition->name)
    return refused_error("field.leader_cannot_leave", "The field leader cannot leave play");
  const auto definition = impl_->actor_definition(actor.value());
  if (definition == nullptr)
    return unknown_error("field.unknown_actor", "Field actor identity is unknown");
  sim::EntityId handle;
  if (core::Status status = impl_->find_active_actor_entity(actor.value(), handle); !status)
    return status;
  impl_->last_removal = FieldRemovalOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::leave_actor;
  impl_->command.actor = actor;
  return core::Status::ok();
}

core::Status FieldRuntime::prepare_leave_object(const FieldObjectId& object)
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::none)
    return refused_error("field.command_pending", "A field command is already pending for the next tick");
  if (!object.valid())
    return unknown_error("field.invalid_identity", "Field object identity is invalid");
  if (impl_->object_definition(object.value()) == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  sim::EntityId handle;
  if (core::Status status = impl_->find_active_object_entity(object.value(), handle); !status)
    return status;
  impl_->last_removal = FieldRemovalOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::leave_object;
  impl_->command.object = object;
  return core::Status::ok();
}

bool FieldRuntime::command_pending() const noexcept
{
  return impl_->command.kind != CommandKind::none;
}

void FieldRuntime::set_pending_interaction_observation(std::string_view kind, std::string_view target,
                                                       std::uint64_t context)
{
  impl_->pending_interaction = InteractionObservation{std::string(kind), std::string(target), context};
}

bool FieldRuntime::has_pending_interaction_observation() const noexcept
{
  return impl_->pending_interaction.has_value();
}

void FieldRuntime::clear_pending_interaction_observation() noexcept
{
  impl_->pending_interaction.reset();
}

const FieldMoveOutcome& FieldRuntime::last_move_outcome() const noexcept
{
  return impl_->last_move;
}

const FieldHandoverOutcome& FieldRuntime::last_handover_outcome() const noexcept
{
  return impl_->last_handover;
}

const FieldRemovalOutcome& FieldRuntime::last_removal_outcome() const noexcept
{
  return impl_->last_removal;
}

core::Status FieldRuntime::actor_entity(const FieldActorId& actor, sim::EntityId& out) const
{
  if (!actor.valid())
    return unknown_error("field.invalid_identity", "Field actor identity is invalid");
  if (impl_->actor_definition(actor.value()) == nullptr)
    return unknown_error("field.unknown_actor", "Field actor identity is unknown");
  return impl_->find_active_actor_entity(actor.value(), out);
}

core::Status FieldRuntime::object_entity(const FieldObjectId& object, sim::EntityId& out) const
{
  if (!object.valid())
    return unknown_error("field.invalid_identity", "Field object identity is invalid");
  if (impl_->object_definition(object.value()) == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  return impl_->find_active_object_entity(object.value(), out);
}

core::Status FieldRuntime::actor_interaction(const FieldActorId& actor, content::ContentId& event_id,
                                             sim::EntityId& out) const
{
  if (!actor.valid())
    return unknown_error("field.invalid_identity", "Field actor identity is invalid");
  const FieldActorDefinition* definition = impl_->actor_definition(actor.value());
  if (definition == nullptr)
    return unknown_error("field.unknown_actor", "Field actor identity is unknown");
  if (!definition->interaction.has_value())
    return refused_error("field.no_interaction", "Field actor has no authored interaction");
  if (core::Status status = impl_->find_active_actor_entity(actor.value(), out); !status)
    return status;
  event_id = definition->interaction->target;
  return core::Status::ok();
}

core::Status FieldRuntime::object_interaction(const FieldObjectId& object, content::ContentId& event_id,
                                              sim::EntityId& out) const
{
  if (!object.valid())
    return unknown_error("field.invalid_identity", "Field object identity is invalid");
  const FieldObjectDefinition* definition = impl_->object_definition(object.value());
  if (definition == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  if (!definition->interaction.has_value())
    return refused_error("field.no_interaction", "Field object has no authored interaction");
  if (core::Status status = impl_->find_active_object_entity(object.value(), out); !status)
    return status;
  event_id = definition->interaction->target;
  return core::Status::ok();
}

core::Status FieldRuntime::leader_info(std::int32_t& x, std::int32_t& y, FieldDirection& facing,
                                       std::uint64_t& steps) const
{
  return impl_->leader_state(x, y, facing, steps);
}

const std::string& FieldRuntime::active_place_name() const noexcept
{
  return impl_->active_place;
}

core::Status FieldRuntime::object_solid(std::string_view object, bool& out) const
{
  if (impl_->object_definition(object) == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  sim::EntityId handle;
  if (core::Status status = impl_->find_active_object_entity(object, handle); !status)
    return status;
  entt::entity entity = entt::null;
  const sim::EntityStore& const_store = impl_->simulation->entities();
  if (core::Status status = impl_->resolve_entity(const_store, handle, entity); !status)
    return status;
  const entt::registry& registry = sim::detail::EntityStoreAccess::registry(const_store);
  if (!registry.all_of<FieldBlockingComponent>(entity))
    return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                               "Field object entity is missing blocking component");
  out = registry.get<FieldBlockingComponent>(entity).solid;
  return core::Status::ok();
}

core::Status FieldRuntime::object_present(std::string_view object, bool& out) const
{
  if (impl_->object_definition(object) == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  out = impl_->active_objects.find(std::string(object)) != impl_->active_objects.end();
  return core::Status::ok();
}

core::Status FieldRuntime::actor_present(std::string_view actor, bool& out) const
{
  if (impl_->actor_definition(actor) == nullptr)
    return unknown_error("field.unknown_actor", "Field actor identity is unknown");
  if (impl_->leader_definition != nullptr && actor == impl_->leader_definition->name)
  {
    out = impl_->initialized && impl_->simulation->entities().is_alive(impl_->leader_entity);
    return core::Status::ok();
  }
  out = impl_->active_actors.find(std::string(actor)) != impl_->active_actors.end();
  return core::Status::ok();
}

core::Status FieldRuntime::set_object_solid(std::string_view object, bool solid)
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  const FieldObjectDefinition* definition = impl_->object_definition(object);
  if (definition == nullptr)
    return unknown_error("field.unknown_object", "Field object identity is unknown");
  sim::EntityId handle;
  if (core::Status status = impl_->find_active_object_entity(object, handle); !status)
    return status;
  entt::entity entity = entt::null;
  sim::EntityStore& store = sim::detail::SimulationAccess::entities(*impl_->simulation);
  if (core::Status status = impl_->resolve_entity(store, handle, entity); !status)
    return status;
  entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
  if (!registry.all_of<FieldObjectComponent, FieldBlockingComponent, FieldPositionComponent>(entity))
    return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                               "Field object entity is missing native components");
  FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
  if (solid && !blocking.solid)
  {
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    if (impl_->actor_at(registry, position.x, position.y).has_value())
    {
      return refused_error("field.object_occupied",
                           "Field object cannot become solid while an actor occupies its cell");
    }
  }
  blocking.solid = solid;
  if (definition->persistent)
    impl_->retained_objects[std::string(object)].solid = solid;
  return core::Status::ok();
}

core::Status FieldRuntime::capture_snapshot(FieldSnapshot& out) const
{
  if (!impl_->initialized)
    return refused_error("field.uninitialized", "Field runtime has no populated scene");
  std::int32_t leader_x = 0;
  std::int32_t leader_y = 0;
  FieldDirection facing = FieldDirection::south;
  std::uint64_t steps = 0;
  if (core::Status status = impl_->leader_state(leader_x, leader_y, facing, steps); !status)
    return status;
  FieldSnapshot snapshot;
  snapshot.version = kFieldSnapshotVersion;
  snapshot.place = restore_id<FieldPlaceId>(impl_->active_place);
  snapshot.leader = FieldLeaderSnapshot{leader_x, leader_y, facing, steps};
  const sim::EntityStore& store = impl_->simulation->entities();
  const entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
  for (const auto& [name, handle] : impl_->active_actors)
  {
    entt::entity entity = entt::null;
    if (core::Status status = impl_->resolve_entity(store, handle, entity); !status)
      return status;
    if (!registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Active actor entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    snapshot.actors.push_back(
      FieldActorSnapshot{restore_id<FieldActorId>(name), position.x, position.y, position.facing, actor.steps});
  }
  for (const auto& [name, handle] : impl_->active_objects)
  {
    entt::entity entity = entt::null;
    if (core::Status status = impl_->resolve_entity(store, handle, entity); !status)
      return status;
    if (!registry.all_of<FieldBlockingComponent, FieldPositionComponent>(entity))
      return core::Status::error(core::ErrorCategory::internal_defect, "field.internal_defect",
                                 "Active object entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
    snapshot.objects.push_back(
      FieldObjectSnapshot{restore_id<FieldObjectId>(name), position.x, position.y, blocking.solid});
  }
  for (const auto& [name, left_play] : impl_->retained_actor_left_play)
    snapshot.persistent_actors.push_back(FieldPersistentActorSnapshot{restore_id<FieldActorId>(name), left_play});
  for (const auto& [name, state] : impl_->retained_objects)
    snapshot.persistent_objects.push_back(
      FieldPersistentObjectSnapshot{restore_id<FieldObjectId>(name), state.solid, state.left_play});
  out = std::move(snapshot);
  return core::Status::ok();
}

core::Status FieldRuntime::validate_snapshot(const FieldSnapshot& snapshot) const
{
  return impl_->validate_snapshot_content(snapshot);
}

core::Status FieldRuntime::validate_store_snapshot(const FieldSnapshot& snapshot,
                                                   const sim::EntityStoreSnapshot& store) const
{
  if (core::Status status = validate_snapshot(snapshot); !status)
    return status;
  std::set<std::pair<std::uint64_t, std::int64_t>> expected;
  const auto actor_payload = [this](const std::string& name) -> std::optional<std::int64_t>
  {
    const auto iterator = impl_->actor_payload_values.find(name);
    return iterator == impl_->actor_payload_values.end() ? std::nullopt : std::optional<std::int64_t>(iterator->second);
  };
  const auto object_payload = [this](const std::string& name) -> std::optional<std::int64_t>
  {
    const auto iterator = impl_->object_payload_values.find(name);
    return iterator == impl_->object_payload_values.end() ? std::nullopt
                                                          : std::optional<std::int64_t>(iterator->second);
  };
  const auto leader_payload = actor_payload(impl_->leader_definition->name);
  if (!leader_payload.has_value())
    return validation_error("Field leader payload identity is unavailable");
  expected.emplace(kFieldActorPayloadTag, *leader_payload);
  for (const FieldActorSnapshot& record : snapshot.actors)
  {
    const auto payload = actor_payload(record.id.value());
    if (!payload.has_value())
      return validation_error("Field snapshot actor payload identity is unavailable");
    expected.emplace(kFieldActorPayloadTag, *payload);
  }
  for (const FieldObjectSnapshot& record : snapshot.objects)
  {
    const auto payload = object_payload(record.id.value());
    if (!payload.has_value())
      return validation_error("Field snapshot object payload identity is unavailable");
    expected.emplace(kFieldObjectPayloadTag, *payload);
  }
  std::set<std::pair<std::uint64_t, std::int64_t>> actual;
  for (const sim::EntitySnapshotRecord& record : store.records)
  {
    if (!record.payload.has_value())
      continue;
    const sim::EntityPayload& payload = *record.payload;
    if (payload.tag != kFieldActorPayloadTag && payload.tag != kFieldObjectPayloadTag)
      continue;
    if (payload.tag == kFieldActorPayloadTag &&
        impl_->actor_definition_by_payload.find(payload.value) == impl_->actor_definition_by_payload.end())
      return validation_error("Field entity store contains an unknown actor payload");
    if (payload.tag == kFieldObjectPayloadTag &&
        impl_->object_definition_by_payload.find(payload.value) == impl_->object_definition_by_payload.end())
      return validation_error("Field entity store contains an unknown object payload");
    if (!actual.emplace(payload.tag, payload.value).second)
      return validation_error("Field entity store contains duplicate field payload entities");
  }
  if (actual != expected)
    return validation_error("Field entity store records do not match the field snapshot");
  return core::Status::ok();
}

core::Status FieldRuntime::restore_snapshot(const FieldSnapshot& snapshot)
{
  if (core::Status status = impl_->validate_snapshot_content(snapshot); !status)
    return status;
  if (core::Status status = validate_store_snapshot(snapshot, impl_->simulation->entities().capture()); !status)
    return status;
  return impl_->restore_snapshot_content(snapshot);
}

void FieldRuntime::append_semantic_text(std::string& out) const
{
  out += "ct-field-state-v1\n";
  if (!impl_->initialized)
  {
    out += "initialized=0\n";
    return;
  }
  out += "initialized=1\n";
  out += "place=";
  core::append_canonical_text(out, impl_->active_place);
  out.push_back('\n');
  std::int32_t leader_x = 0;
  std::int32_t leader_y = 0;
  FieldDirection facing = FieldDirection::south;
  std::uint64_t steps = 0;
  if (impl_->leader_state(leader_x, leader_y, facing, steps))
  {
    out += "leader=" + std::to_string(leader_x) + "," + std::to_string(leader_y) + "," + content::to_string(facing) +
           "," + std::to_string(steps) + "\n";
  }
  const sim::EntityStore& store = impl_->simulation->entities();
  const entt::registry& registry = sim::detail::EntityStoreAccess::registry(store);
  for (const auto& [name, handle] : impl_->active_actors)
  {
    entt::entity entity = entt::null;
    if (!impl_->resolve_entity(store, handle, entity) ||
        !registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      continue;
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    out += "actor=";
    core::append_canonical_text(out, name);
    out += ":" + std::to_string(position.x) + "," + std::to_string(position.y) + "," +
           content::to_string(position.facing) + "," + std::to_string(actor.steps) + "\n";
  }
  for (const auto& [name, handle] : impl_->active_objects)
  {
    entt::entity entity = entt::null;
    if (!impl_->resolve_entity(store, handle, entity) ||
        !registry.all_of<FieldBlockingComponent, FieldPositionComponent>(entity))
      continue;
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
    out += "object=";
    core::append_canonical_text(out, name);
    out +=
      ":" + std::to_string(position.x) + "," + std::to_string(position.y) + "," + (blocking.solid ? "1" : "0") + "\n";
  }
  for (const auto& [name, left_play] : impl_->retained_actor_left_play)
  {
    out += "retained_actor=";
    core::append_canonical_text(out, name);
    out += left_play ? ":1\n" : ":0\n";
  }
  for (const auto& [name, state] : impl_->retained_objects)
  {
    out += "retained_object=";
    core::append_canonical_text(out, name);
    out += state.solid ? ":1:" : ":0:";
    out += state.left_play ? "1\n" : "0\n";
  }
}

std::uint64_t FieldRuntime::semantic_fingerprint() const
{
  std::string text;
  append_semantic_text(text);
  return core::fnv1a64(text);
}

} // namespace ct::field
