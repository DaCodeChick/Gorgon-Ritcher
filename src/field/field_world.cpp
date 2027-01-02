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

namespace CT::Field
{

namespace
{

using Content::ContentID;
using Content::ContentLimits;
using Content::ContentReference;
using Content::FieldActorDefinition;
using Content::FieldActorRole;
using Content::FieldConnection;
using Content::FieldDirection;
using Content::FieldMapDefinition;
using Content::FieldObjectDefinition;
using Content::FieldPlaceDefinition;
using Content::FieldWorldDefinition;

inline constexpr std::uint64_t FieldActorPayloadTag = 0x4649454C44410001ULL;
inline constexpr std::uint64_t FieldObjectPayloadTag = 0x4649454C44420002ULL;

Core::Status InvalidIdentityError(std::string_view text)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_identity",
                             "Field local identity '" + std::string(text) +
                               "' must be a lowercase token within the configured limit");
}

template <typename ID>
ID RestoreID(const std::string& text)
{
  ID out;
  const Core::Status status = ID::Parse(text, out, ContentLimits{});
  return status ? out : ID{};
}

Core::Status ValidationError(std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_snapshot", std::move(message));
}

Core::Status UnknownError(std::string_view code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::string(code), std::move(message));
}

Core::Status RefusedError(std::string_view code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Refused, std::string(code), std::move(message));
}

std::int32_t DxFor(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::North:
      return 0;
    case FieldDirection::East:
      return 1;
    case FieldDirection::South:
      return 0;
    case FieldDirection::West:
      return -1;
  }
  return 0;
}

std::int32_t DyFor(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::North:
      return -1;
    case FieldDirection::East:
      return 0;
    case FieldDirection::South:
      return 1;
    case FieldDirection::West:
      return 0;
  }
  return 0;
}

bool ValidDirection(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::North:
    case FieldDirection::East:
    case FieldDirection::South:
    case FieldDirection::West:
      return true;
  }
  return false;
}

const FieldMapDefinition* FindMap(const FieldWorldDefinition& world, std::string_view name)
{
  for (const FieldMapDefinition& map : world.maps)
    if (map.name == name)
      return &map;
  return nullptr;
}

bool InBounds(const FieldMapDefinition& map, std::int32_t x, std::int32_t y) noexcept
{
  return x >= 0 && y >= 0 && x < map.width && y < map.height;
}

bool PassableAt(const FieldMapDefinition& map, std::int32_t x, std::int32_t y) noexcept
{
  if (!InBounds(map, x, y))
    return false;
  return Content::FieldTilePassable(map.rows[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]);
}

struct FieldActorComponent final
{
  std::string name{};
  FieldActorRole role{FieldActorRole::NPC};
  bool persistent{false};
  bool hasInteraction{false};
  ContentReference interaction{};
  std::uint64_t steps{0};
};

struct FieldPositionComponent final
{
  std::int32_t x{0};
  std::int32_t y{0};
  FieldDirection facing{FieldDirection::South};
};

struct FieldObjectComponent final
{
  std::string name{};
  bool authoredBlocking{true};
  bool persistent{false};
  bool hasInteraction{false};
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
  bool leftPlay{false};
};

enum class CommandKind : std::uint8_t
{
  None,
  Move,
  Handover,
  LeaveActor,
  LeaveObject,
};

struct PendingCommand final
{
  CommandKind kind{CommandKind::None};
  FieldDirection direction{FieldDirection::South};
  FieldPlaceID destination{};
  std::int32_t x{0};
  std::int32_t y{0};
  FieldActorID actor{};
  FieldObjectID object{};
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
  const Content::ResolvedContent* resolved{nullptr};
  const FieldWorldDefinition* world{nullptr};
  ContentID worldID{};
  Sim::Simulation* simulation{nullptr};
  bool initialized{false};

  std::map<std::string, const FieldMapDefinition*> maps{};
  std::map<std::string, const FieldPlaceDefinition*> places{};
  std::map<std::string, const FieldActorDefinition*> actors{};
  std::map<std::string, const FieldObjectDefinition*> objects{};
  const FieldActorDefinition* leaderDefinition{nullptr};
  std::map<std::string, std::int64_t> actorPayloadValues{};
  std::map<std::string, std::int64_t> objectPayloadValues{};
  std::map<std::int64_t, const FieldActorDefinition*> actorDefinitionByPayload{};
  std::map<std::int64_t, const FieldObjectDefinition*> objectDefinitionByPayload{};

  std::string activePlace{};
  const FieldPlaceDefinition* activePlaceDefinition{nullptr};
  const FieldMapDefinition* activeMap{nullptr};
  Sim::EntityID leaderEntity{};
  std::map<std::string, Sim::EntityID> activeActors{};
  std::map<std::string, Sim::EntityID> activeObjects{};
  std::map<std::string, bool> retainedActorLeftPlay{};
  std::map<std::string, RetainedObjectState> retainedObjects{};

  PendingCommand command{};
  std::optional<InteractionObservation> pendingInteraction{};
  FieldMoveOutcome lastMove{};
  FieldHandoverOutcome lastHandover{};
  FieldRemovalOutcome lastRemoval{};

  Impl() = default;
  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;

  Core::Status ResolveEntity(const Sim::EntityStore& store, Sim::EntityID handle, entt::entity& out) const
  {
    return Sim::Detail::EntityStoreAccess::Resolve(store, handle, out);
  }

  const FieldActorDefinition* ActorDefinition(std::string_view name) const
  {
    const auto iterator = actors.find(std::string(name));
    return iterator == actors.end() ? nullptr : iterator->second;
  }

  const FieldObjectDefinition* ObjectDefinition(std::string_view name) const
  {
    const auto iterator = objects.find(std::string(name));
    return iterator == objects.end() ? nullptr : iterator->second;
  }

  Core::Status SpawnActor(Sim::EntityStore& store, const FieldActorDefinition& definition, std::int32_t x,
                          std::int32_t y, FieldDirection facing, std::uint64_t steps, Sim::EntityID& out)
  {
    Sim::EntityID handle;
    if (Core::Status status = store.Create(handle); !status)
      return status;
    const auto payloadIterator = actorPayloadValues.find(definition.name);
    if (payloadIterator == actorPayloadValues.end())
    {
      (void)store.Destroy(handle);
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Field actor payload identity is unavailable");
    }
    if (Core::Status status =
          store.SetPayload(handle, Sim::EntityPayload{FieldActorPayloadTag, payloadIterator->second});
        !status)
    {
      (void)store.Destroy(handle);
      return status;
    }
    entt::entity entity = entt::null;
    if (Core::Status status = ResolveEntity(store, handle, entity); !status)
    {
      (void)store.Destroy(handle);
      return status;
    }
    try
    {
      entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
      FieldActorComponent actor;
      actor.name = definition.name;
      actor.role = definition.role;
      actor.persistent = definition.persistent;
      actor.hasInteraction = definition.interaction.has_value();
      if (definition.interaction.has_value())
        actor.interaction = *definition.interaction;
      actor.steps = steps;
      registry.emplace<FieldActorComponent>(entity, std::move(actor));
      registry.emplace<FieldPositionComponent>(entity, FieldPositionComponent{x, y, facing});
      registry.emplace<FieldSceneTag>(entity);
    }
    catch (const std::exception&)
    {
      (void)store.Destroy(handle);
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "field.allocation_failed",
                                 "Unable to allocate native field actor components");
    }
    out = handle;
    return Core::Status::Ok();
  }

  Core::Status SpawnObject(Sim::EntityStore& store, const FieldObjectDefinition& definition, bool solid,
                           Sim::EntityID& out)
  {
    Sim::EntityID handle;
    if (Core::Status status = store.Create(handle); !status)
      return status;
    const auto payloadIterator = objectPayloadValues.find(definition.name);
    if (payloadIterator == objectPayloadValues.end())
    {
      (void)store.Destroy(handle);
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Field object payload identity is unavailable");
    }
    if (Core::Status status =
          store.SetPayload(handle, Sim::EntityPayload{FieldObjectPayloadTag, payloadIterator->second});
        !status)
    {
      (void)store.Destroy(handle);
      return status;
    }
    entt::entity entity = entt::null;
    if (Core::Status status = ResolveEntity(store, handle, entity); !status)
    {
      (void)store.Destroy(handle);
      return status;
    }
    try
    {
      entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
      FieldObjectComponent object;
      object.name = definition.name;
      object.authoredBlocking = definition.blocking;
      object.persistent = definition.persistent;
      object.hasInteraction = definition.interaction.has_value();
      if (definition.interaction.has_value())
        object.interaction = *definition.interaction;
      registry.emplace<FieldObjectComponent>(entity, std::move(object));
      registry.emplace<FieldBlockingComponent>(entity, FieldBlockingComponent{solid});
      registry.emplace<FieldPositionComponent>(
        entity, FieldPositionComponent{definition.x, definition.y, FieldDirection::South});
      registry.emplace<FieldSceneTag>(entity);
    }
    catch (const std::exception&)
    {
      (void)store.Destroy(handle);
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "field.allocation_failed",
                                 "Unable to allocate native field object components");
    }
    out = handle;
    return Core::Status::Ok();
  }

  Core::Status SpawnSceneContents(Sim::EntityStore& store)
  {
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::NPC || definition->place != activePlace)
        continue;
      if (definition->persistent)
      {
        const auto retained = retainedActorLeftPlay.find(name);
        if (retained != retainedActorLeftPlay.end() && retained->second)
          continue;
      }
      Sim::EntityID handle;
      if (Core::Status status =
            SpawnActor(store, *definition, definition->x, definition->y, definition->facing, 0, handle);
          !status)
        return status;
      activeActors.emplace(name, handle);
    }
    for (const auto& [name, definition] : objects)
    {
      if (definition->place != activePlace)
        continue;
      bool solid = definition->blocking;
      if (definition->persistent)
      {
        const auto retained = retainedObjects.find(name);
        if (retained == retainedObjects.end())
          return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                     "Persistent field object state is unavailable");
        if (retained->second.leftPlay)
          continue;
        solid = retained->second.solid;
      }
      Sim::EntityID handle;
      if (Core::Status status = SpawnObject(store, *definition, solid, handle); !status)
        return status;
      activeObjects.emplace(name, handle);
    }
    return Core::Status::Ok();
  }

  std::optional<entt::entity> ActorAt(entt::registry& registry, std::int32_t x, std::int32_t y) const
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

  std::optional<std::string> SolidObjectAt(entt::registry& registry, std::int32_t x, std::int32_t y) const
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

  const FieldConnection* ConnectionFrom(const FieldPlaceDefinition& place, std::int32_t x, std::int32_t y) const
  {
    for (const FieldConnection& connection : place.connections)
      if (connection.fromX == x && connection.fromY == y)
        return &connection;
    return nullptr;
  }

  std::string ArrivalBlockReason(std::string_view placeName, std::int32_t x, std::int32_t y) const
  {
    const auto placeIterator = places.find(std::string(placeName));
    if (placeIterator == places.end())
      return "blocked_boundary";
    const FieldPlaceDefinition& place = *placeIterator->second;
    const FieldMapDefinition* map = FindMap(*world, place.map);
    if (map == nullptr || !InBounds(*map, x, y))
      return "blocked_boundary";
    if (!PassableAt(*map, x, y))
      return "blocked_tile";
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::NPC || definition->place != place.name)
        continue;
      if (definition->persistent)
      {
        const auto retained = retainedActorLeftPlay.find(name);
        if (retained != retainedActorLeftPlay.end() && retained->second)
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
        const auto retained = retainedObjects.find(name);
        if (retained == retainedObjects.end())
          return "blocked_object";
        if (retained->second.leftPlay)
          continue;
        solid = retained->second.solid;
      }
      if (solid && definition->x == x && definition->y == y)
        return "blocked_object";
    }
    return {};
  }

  Core::Status LeaderState(std::int32_t& x, std::int32_t& y, FieldDirection& facing, std::uint64_t& steps) const
  {
    if (!initialized)
      return RefusedError("field.uninitialized", "Field runtime has no populated scene");
    const Sim::EntityStore& store = simulation->Entities();
    if (!store.IsAlive(leaderEntity))
      return Core::Status::Error(Core::ErrorCategory::Validation, "field.leader_unavailable",
                                 "Field leader entity is not live");
    entt::entity entity = entt::null;
    if (Core::Status status = ResolveEntity(store, leaderEntity, entity); !status)
      return status;
    const entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
    if (!registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Field leader entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    x = position.x;
    y = position.y;
    facing = position.facing;
    steps = actor.steps;
    return Core::Status::Ok();
  }

  Core::Status DestroySceneEntities(Sim::EntityStore& store)
  {
    if (store.IsAlive(leaderEntity))
    {
      if (Core::Status status = store.Destroy(leaderEntity); !status)
        return status;
    }
    leaderEntity = Sim::EntityID{};
    for (const auto& [name, handle] : activeActors)
    {
      (void)name;
      if (store.IsAlive(handle))
      {
        if (Core::Status status = store.Destroy(handle); !status)
          return status;
      }
    }
    activeActors.clear();
    for (const auto& [name, handle] : activeObjects)
    {
      (void)name;
      if (store.IsAlive(handle))
      {
        if (Core::Status status = store.Destroy(handle); !status)
          return status;
      }
    }
    activeObjects.clear();
    return Core::Status::Ok();
  }

  Core::Status PerformHandover(Sim::EntityStore& store, std::string_view destination, std::int32_t x, std::int32_t y,
                               FieldDirection facing, std::uint64_t steps, Sim::SimulationContext* context)
  {
    const std::string source = activePlace;
    if (Core::Status status = DestroySceneEntities(store); !status)
      return status;
    const auto placeIterator = places.find(std::string(destination));
    if (placeIterator == places.end())
      return Core::Status::Error(Core::ErrorCategory::Validation, "field.unknown_place",
                                 "Field handover destination place is unknown");
    activePlace = placeIterator->first;
    activePlaceDefinition = placeIterator->second;
    activeMap = FindMap(*world, activePlaceDefinition->map);
    if (activeMap == nullptr)
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Field handover destination map is unavailable");
    if (Core::Status status = SpawnActor(store, *leaderDefinition, x, y, facing, steps, leaderEntity); !status)
      return status;
    if (Core::Status status = SpawnSceneContents(store); !status)
      return status;
    if (context != nullptr && context->TracingEnabled())
    {
      std::string label = "field_handover:";
      label += source;
      label += "->";
      label += activePlace;
      label.push_back('@');
      label += std::to_string(x);
      label.push_back(',');
      label += std::to_string(y);
      context->Observe(label, static_cast<std::int64_t>(steps));
    }
    return Core::Status::Ok();
  }

  void RecordMoveTrace(Sim::SimulationContext& context, FieldDirection direction, std::int32_t tx, std::int32_t ty,
                       const FieldMoveOutcome& outcome) const
  {
    if (!context.TracingEnabled())
      return;
    std::string request = "field_move_request:";
    request += Content::ToString(direction);
    context.Observe(request, static_cast<std::int64_t>(context.TickIndex()));
    std::string result = "field_move_result:";
    result += Content::ToString(direction);
    result.push_back(':');
    result += outcome.reason;
    result.push_back(':');
    result += std::to_string(tx);
    result.push_back(',');
    result += std::to_string(ty);
    context.Observe(result, outcome.moved ? 1 : 0);
    if (!outcome.moved)
    {
      std::string passability = "field_passability:";
      passability += outcome.reason;
      context.Observe(passability, 0);
    }
  }

  Core::Status ExecuteMove(const PendingCommand& pendingCommand, Sim::SimulationContext& context)
  {
    FieldMoveOutcome outcome;
    Sim::EntityStore& store = context.Entities();
    if (!initialized || !store.IsAlive(leaderEntity) || activePlaceDefinition == nullptr || activeMap == nullptr)
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Field leader scene is unavailable");
    entt::entity leader = entt::null;
    if (Core::Status status = ResolveEntity(store, leaderEntity, leader); !status)
      return status;
    entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
    FieldPositionComponent& position = registry.get<FieldPositionComponent>(leader);
    FieldActorComponent& actor = registry.get<FieldActorComponent>(leader);
    const std::int32_t tx = position.x + DxFor(pendingCommand.direction);
    const std::int32_t ty = position.y + DyFor(pendingCommand.direction);
    std::string reason;
    if (!InBounds(*activeMap, tx, ty))
    {
      reason = "blocked_boundary";
    }
    else if (!PassableAt(*activeMap, tx, ty))
    {
      reason = "blocked_tile";
    }
    else if (ActorAt(registry, tx, ty).has_value())
    {
      reason = "blocked_actor";
    }
    else if (SolidObjectAt(registry, tx, ty).has_value())
    {
      reason = "blocked_object";
    }
    else
    {
      const FieldConnection* connection = ConnectionFrom(*activePlaceDefinition, tx, ty);
      if (connection != nullptr)
      {
        const std::string blocked = ArrivalBlockReason(connection->targetPlace, connection->toX, connection->toY);
        if (!blocked.empty())
        {
          reason = blocked;
        }
        else
        {
          const FieldDirection facing = pendingCommand.direction;
          const std::uint64_t steps = actor.steps + 1u;
          if (Core::Status status = PerformHandover(store, connection->targetPlace, connection->toX, connection->toY,
                                                    facing, steps, &context);
              !status)
            return status;
          outcome.moved = true;
          outcome.transitioned = true;
          outcome.reason = "transitioned";
          outcome.place = RestoreID<FieldPlaceID>(activePlace);
          outcome.x = connection->toX;
          outcome.y = connection->toY;
          outcome.facing = facing;
          outcome.steps = steps;
          lastMove = outcome;
          RecordMoveTrace(context, pendingCommand.direction, tx, ty, outcome);
          return Core::Status::Ok();
        }
      }
      else
      {
        position.x = tx;
        position.y = ty;
        position.facing = pendingCommand.direction;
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
    outcome.place = RestoreID<FieldPlaceID>(activePlace);
    lastMove = outcome;
    RecordMoveTrace(context, pendingCommand.direction, tx, ty, outcome);
    return Core::Status::Ok();
  }

  Core::Status ExecuteHandover(const PendingCommand& pendingCommand, Sim::SimulationContext& context)
  {
    Sim::EntityStore& store = context.Entities();
    FieldHandoverOutcome outcome;
    outcome.source = RestoreID<FieldPlaceID>(activePlace);
    outcome.destination = pendingCommand.destination;
    outcome.x = pendingCommand.x;
    outcome.y = pendingCommand.y;
    std::int32_t leaderX = 0;
    std::int32_t leaderY = 0;
    FieldDirection facing = FieldDirection::South;
    std::uint64_t steps = 0;
    if (Core::Status status = LeaderState(leaderX, leaderY, facing, steps); !status)
      return status;
    const std::string blocked =
      ArrivalBlockReason(pendingCommand.destination.Value(), pendingCommand.x, pendingCommand.y);
    if (!blocked.empty())
    {
      outcome.transitioned = false;
      outcome.reason = blocked;
      lastHandover = outcome;
      if (context.TracingEnabled())
      {
        std::string label = "field_handover_refused:";
        label += pendingCommand.destination.Value();
        label.push_back(':');
        label += blocked;
        context.Observe(label, 0);
      }
      return Core::Status::Ok();
    }
    if (Core::Status status = PerformHandover(store, pendingCommand.destination.Value(), pendingCommand.x,
                                              pendingCommand.y, facing, steps, &context);
        !status)
      return status;
    outcome.transitioned = true;
    outcome.reason = "handover";
    lastHandover = outcome;
    return Core::Status::Ok();
  }

  Core::Status ExecuteLeaveActor(const PendingCommand& pendingCommand, Sim::SimulationContext& context)
  {
    Sim::EntityStore& store = context.Entities();
    FieldRemovalOutcome outcome;
    const std::string name = pendingCommand.actor.Value();
    const auto iterator = activeActors.find(name);
    if (iterator == activeActors.end() || !store.IsAlive(iterator->second))
    {
      outcome.removed = false;
      outcome.reason = "not_present";
      lastRemoval = outcome;
      return Core::Status::Ok();
    }
    const Sim::EntityID handle = iterator->second;
    if (Core::Status status = store.Destroy(handle); !status)
      return status;
    activeActors.erase(iterator);
    const FieldActorDefinition* definition = ActorDefinition(name);
    if (definition != nullptr && definition->persistent)
      retainedActorLeftPlay[name] = true;
    outcome.removed = true;
    outcome.reason = "removed";
    lastRemoval = outcome;
    if (context.TracingEnabled())
    {
      std::string label = "field_leave_play:actor:";
      label += name;
      context.Observe(label, 1);
    }
    return Core::Status::Ok();
  }

  Core::Status ExecuteLeaveObject(const PendingCommand& pendingCommand, Sim::SimulationContext& context)
  {
    Sim::EntityStore& store = context.Entities();
    FieldRemovalOutcome outcome;
    const std::string name = pendingCommand.object.Value();
    const auto iterator = activeObjects.find(name);
    if (iterator == activeObjects.end() || !store.IsAlive(iterator->second))
    {
      outcome.removed = false;
      outcome.reason = "not_present";
      lastRemoval = outcome;
      return Core::Status::Ok();
    }
    const Sim::EntityID handle = iterator->second;
    if (Core::Status status = store.Destroy(handle); !status)
      return status;
    activeObjects.erase(iterator);
    const FieldObjectDefinition* definition = ObjectDefinition(name);
    if (definition != nullptr && definition->persistent)
    {
      RetainedObjectState& retained = retainedObjects[name];
      retained.leftPlay = true;
    }
    outcome.removed = true;
    outcome.reason = "removed";
    lastRemoval = outcome;
    if (context.TracingEnabled())
    {
      std::string label = "field_leave_play:object:";
      label += name;
      context.Observe(label, 1);
    }
    return Core::Status::Ok();
  }

  Core::Status RunSystem(Sim::SimulationContext& context)
  {
    if (pendingInteraction.has_value())
    {
      if (context.TracingEnabled())
      {
        std::string label = "field_interaction:";
        label += pendingInteraction->kind;
        label.push_back(':');
        label += pendingInteraction->target;
        context.Observe(label, static_cast<std::int64_t>(pendingInteraction->context));
      }
      pendingInteraction.reset();
    }
    if (command.kind == CommandKind::None)
      return Core::Status::Ok();
    const PendingCommand pendingCommand = command;
    command = PendingCommand{};
    switch (pendingCommand.kind)
    {
      case CommandKind::None:
        return Core::Status::Ok();
      case CommandKind::Move:
        return ExecuteMove(pendingCommand, context);
      case CommandKind::Handover:
        return ExecuteHandover(pendingCommand, context);
      case CommandKind::LeaveActor:
        return ExecuteLeaveActor(pendingCommand, context);
      case CommandKind::LeaveObject:
        return ExecuteLeaveObject(pendingCommand, context);
    }
    return Core::Status::Ok();
  }

  Core::Status FindActiveActorEntity(std::string_view name, Sim::EntityID& out) const
  {
    const Sim::EntityStore& store = simulation->Entities();
    if (!initialized)
      return RefusedError("field.uninitialized", "Field runtime has no populated scene");
    if (leaderDefinition != nullptr && leaderDefinition->name == name)
    {
      if (!store.IsAlive(leaderEntity))
        return UnknownError("field.actor_not_present", "Field leader is not live");
      out = leaderEntity;
      return Core::Status::Ok();
    }
    const auto iterator = activeActors.find(std::string(name));
    if (iterator == activeActors.end() || !store.IsAlive(iterator->second))
      return UnknownError("field.actor_not_present", "Field actor is not active in the current scene");
    out = iterator->second;
    return Core::Status::Ok();
  }

  Core::Status FindActiveObjectEntity(std::string_view name, Sim::EntityID& out) const
  {
    const Sim::EntityStore& store = simulation->Entities();
    if (!initialized)
      return RefusedError("field.uninitialized", "Field runtime has no populated scene");
    const auto iterator = activeObjects.find(std::string(name));
    if (iterator == activeObjects.end() || !store.IsAlive(iterator->second))
      return UnknownError("field.object_not_present", "Field object is not active in the current scene");
    out = iterator->second;
    return Core::Status::Ok();
  }

  Core::Status ValidateSnapshotContent(const FieldSnapshot& snapshot) const
  {
    if (snapshot.version != FieldSnapshotVersion)
      return ValidationError("Field snapshot version is not supported");
    if (!snapshot.place.Valid() || places.find(snapshot.place.Value()) == places.end())
      return ValidationError("Field snapshot place identity is unknown");
    const auto placeIterator = places.find(snapshot.place.Value());
    const FieldPlaceDefinition& place = *placeIterator->second;
    const FieldMapDefinition* map = FindMap(*world, place.map);
    if (map == nullptr)
      return ValidationError("Field snapshot place map is unavailable");
    if (!ValidDirection(snapshot.leader.facing))
      return ValidationError("Field snapshot leader facing direction is invalid");
    if (!InBounds(*map, snapshot.leader.x, snapshot.leader.y) ||
        !PassableAt(*map, snapshot.leader.x, snapshot.leader.y))
    {
      return ValidationError("Field snapshot leader position is not a passable map cell");
    }
    std::set<std::pair<std::int32_t, std::int32_t>> occupied;
    occupied.emplace(snapshot.leader.x, snapshot.leader.y);

    std::set<std::string> expectedPersistentActors;
    for (const auto& [name, definition] : actors)
      if (definition->role == FieldActorRole::NPC && definition->persistent)
        expectedPersistentActors.insert(name);
    if (snapshot.persistentActors.size() != expectedPersistentActors.size())
      return ValidationError("Field snapshot persistent actor records are incomplete");
    for (std::size_t index = 0; index < snapshot.persistentActors.size(); ++index)
    {
      const FieldPersistentActorSnapshot& record = snapshot.persistentActors[index];
      if (!record.id.Valid() || ActorDefinition(record.id.Value()) == nullptr)
        return ValidationError("Field snapshot persistent actor identity is unknown");
      const FieldActorDefinition* definition = ActorDefinition(record.id.Value());
      if (definition->role != FieldActorRole::NPC || !definition->persistent)
        return ValidationError("Field snapshot persistent actor record does not match a persistent actor");
      if (index > 0u && !(snapshot.persistentActors[index - 1u].id < record.id))
        return ValidationError("Field snapshot persistent actor records are not in canonical order");
      if (expectedPersistentActors.find(record.id.Value()) == expectedPersistentActors.end())
        return ValidationError("Field snapshot persistent actor record is unexpected");
    }

    std::set<std::string> expectedPersistentObjects;
    for (const auto& [name, definition] : objects)
      if (definition->persistent)
        expectedPersistentObjects.insert(name);
    if (snapshot.persistentObjects.size() != expectedPersistentObjects.size())
      return ValidationError("Field snapshot persistent object records are incomplete");
    for (std::size_t index = 0; index < snapshot.persistentObjects.size(); ++index)
    {
      const FieldPersistentObjectSnapshot& record = snapshot.persistentObjects[index];
      if (!record.id.Valid() || ObjectDefinition(record.id.Value()) == nullptr)
        return ValidationError("Field snapshot persistent object identity is unknown");
      const FieldObjectDefinition* definition = ObjectDefinition(record.id.Value());
      if (!definition->persistent)
        return ValidationError("Field snapshot persistent object record does not match a persistent object");
      if (index > 0u && !(snapshot.persistentObjects[index - 1u].id < record.id))
        return ValidationError("Field snapshot persistent object records are not in canonical order");
      if (expectedPersistentObjects.find(record.id.Value()) == expectedPersistentObjects.end())
        return ValidationError("Field snapshot persistent object record is unexpected");
    }

    std::set<std::string> activeActorNames;
    for (std::size_t index = 0; index < snapshot.actors.size(); ++index)
    {
      const FieldActorSnapshot& record = snapshot.actors[index];
      if (!record.id.Valid())
        return ValidationError("Field snapshot actor identity is invalid");
      const FieldActorDefinition* definition = ActorDefinition(record.id.Value());
      if (definition == nullptr || definition->role != FieldActorRole::NPC || definition->place != place.name)
        return ValidationError("Field snapshot actor does not belong to the active place");
      if (!activeActorNames.insert(record.id.Value()).second)
        return ValidationError("Field snapshot actor is duplicated");
      if (index > 0u && !(snapshot.actors[index - 1u].id < record.id))
        return ValidationError("Field snapshot actors are not in canonical order");
      if (definition->persistent)
      {
        for (const FieldPersistentActorSnapshot& retained : snapshot.persistentActors)
          if (retained.id == record.id && retained.leftPlay)
            return ValidationError("Field snapshot contains a persistent actor that already left play");
      }
      if (!ValidDirection(record.facing))
        return ValidationError("Field snapshot actor facing direction is invalid");
      if (!InBounds(*map, record.x, record.y) || !PassableAt(*map, record.x, record.y))
        return ValidationError("Field snapshot actor position is not a passable map cell");
      if (!occupied.emplace(record.x, record.y).second)
        return ValidationError("Field snapshot actor position overlaps another placement");
    }
    for (const auto& [name, definition] : actors)
    {
      if (definition->role != FieldActorRole::NPC || definition->place != place.name || !definition->persistent)
        continue;
      bool leftPlay = false;
      for (const FieldPersistentActorSnapshot& retained : snapshot.persistentActors)
        if (retained.id.Value() == name)
          leftPlay = retained.leftPlay;
      const bool present = activeActorNames.find(name) != activeActorNames.end();
      if (!leftPlay && !present)
        return ValidationError("Field snapshot omits an active persistent actor");
    }

    std::set<std::string> activeObjectNames;
    for (std::size_t index = 0; index < snapshot.objects.size(); ++index)
    {
      const FieldObjectSnapshot& record = snapshot.objects[index];
      if (!record.id.Valid())
        return ValidationError("Field snapshot object identity is invalid");
      const FieldObjectDefinition* definition = ObjectDefinition(record.id.Value());
      if (definition == nullptr || definition->place != place.name)
        return ValidationError("Field snapshot object does not belong to the active place");
      if (!activeObjectNames.insert(record.id.Value()).second)
        return ValidationError("Field snapshot object is duplicated");
      if (index > 0u && !(snapshot.objects[index - 1u].id < record.id))
        return ValidationError("Field snapshot objects are not in canonical order");
      if (!InBounds(*map, record.x, record.y) || !PassableAt(*map, record.x, record.y))
        return ValidationError("Field snapshot object position is not a passable map cell");
      if (!occupied.emplace(record.x, record.y).second)
        return ValidationError("Field snapshot object position overlaps another placement");
      if (definition->persistent)
      {
        for (const FieldPersistentObjectSnapshot& retained : snapshot.persistentObjects)
        {
          if (retained.id != record.id)
            continue;
          if (retained.leftPlay)
            return ValidationError("Field snapshot contains a persistent object that already left play");
          if (retained.solid != record.solid)
            return ValidationError("Field snapshot object solid state disagrees with retained state");
        }
      }
    }
    for (const auto& [name, definition] : objects)
    {
      if (definition->place != place.name || !definition->persistent)
        continue;
      bool leftPlay = false;
      for (const FieldPersistentObjectSnapshot& retained : snapshot.persistentObjects)
        if (retained.id.Value() == name)
          leftPlay = retained.leftPlay;
      const bool present = activeObjectNames.find(name) != activeObjectNames.end();
      if (!leftPlay && !present)
        return ValidationError("Field snapshot omits an active persistent object");
    }
    return Core::Status::Ok();
  }

  Core::Status ValidateRestoredEntity(Sim::EntityStore& store, Sim::EntityID& handle, std::uint64_t expectedTag,
                                      std::int64_t expectedValue) const
  {
    if (!store.IsAlive(handle))
      return ValidationError("Field snapshot entity handle is stale or missing");
    Sim::EntityPayload payload;
    if (Core::Status status = store.GetPayload(handle, payload); !status)
      return status;
    if (payload.tag != expectedTag || payload.value != expectedValue)
      return ValidationError("Field snapshot entity payload does not match its semantic identity");
    return Core::Status::Ok();
  }

  Core::Status RestoreSnapshotContent(const FieldSnapshot& snapshot)
  {
    Sim::EntityStore& store = Sim::Detail::SimulationAccess::Entities(*simulation);
    const auto actorPayload = [this](const std::string& name) -> std::optional<std::int64_t>
    {
      const auto iterator = actorPayloadValues.find(name);
      if (iterator == actorPayloadValues.end())
        return std::nullopt;
      return iterator->second;
    };
    const auto objectPayload = [this](const std::string& name) -> std::optional<std::int64_t>
    {
      const auto iterator = objectPayloadValues.find(name);
      if (iterator == objectPayloadValues.end())
        return std::nullopt;
      return iterator->second;
    };

    std::map<std::int64_t, Sim::EntityID> actorEntitiesByPayload;
    std::map<std::int64_t, Sim::EntityID> objectEntitiesByPayload;
    for (const Sim::EntityID handle : store.AliveEntities())
    {
      if (!store.HasPayload(handle))
        continue;
      Sim::EntityPayload payload;
      if (Core::Status status = store.GetPayload(handle, payload); !status)
        return status;
      if (payload.tag == FieldActorPayloadTag)
      {
        if (!actorEntitiesByPayload.emplace(payload.value, handle).second)
          return ValidationError("Field entity store contains duplicate actor payloads");
      }
      else if (payload.tag == FieldObjectPayloadTag)
      {
        if (!objectEntitiesByPayload.emplace(payload.value, handle).second)
          return ValidationError("Field entity store contains duplicate object payloads");
      }
    }

    std::map<std::string, Sim::EntityID> newActorEntities;
    std::map<std::string, Sim::EntityID> newObjectEntities;
    Sim::EntityID newLeaderEntity;
    const auto leaderPayload = actorPayload(leaderDefinition->name);
    if (!leaderPayload.has_value())
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Leader payload identity is unavailable");
    const auto leaderIterator = actorEntitiesByPayload.find(*leaderPayload);
    if (leaderIterator == actorEntitiesByPayload.end())
      return ValidationError("Field entity store is missing the leader entity");
    newLeaderEntity = leaderIterator->second;

    for (const FieldActorSnapshot& record : snapshot.actors)
    {
      const FieldActorDefinition* definition = ActorDefinition(record.id.Value());
      const auto payload = actorPayload(record.id.Value());
      if (definition == nullptr || !payload.has_value())
        return ValidationError("Field snapshot actor payload identity is unavailable");
      const auto iterator = actorEntitiesByPayload.find(*payload);
      if (iterator == actorEntitiesByPayload.end())
        return ValidationError("Field entity store is missing a snapshot actor");
      newActorEntities.emplace(record.id.Value(), iterator->second);
    }
    for (const FieldObjectSnapshot& record : snapshot.objects)
    {
      const FieldObjectDefinition* definition = ObjectDefinition(record.id.Value());
      const auto payload = objectPayload(record.id.Value());
      if (definition == nullptr || !payload.has_value())
        return ValidationError("Field snapshot object payload identity is unavailable");
      const auto iterator = objectEntitiesByPayload.find(*payload);
      if (iterator == objectEntitiesByPayload.end())
        return ValidationError("Field entity store is missing a snapshot object");
      newObjectEntities.emplace(record.id.Value(), iterator->second);
    }
    if (actorEntitiesByPayload.size() != newActorEntities.size() + 1u ||
        objectEntitiesByPayload.size() != newObjectEntities.size())
      return ValidationError("Field entity store contains unexpected field entities");

    try
    {
      entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
      for (const FieldActorSnapshot& record : snapshot.actors)
      {
        const FieldActorDefinition* definition = ActorDefinition(record.id.Value());
        Sim::EntityID handle = newActorEntities.at(record.id.Value());
        entt::entity entity = entt::null;
        if (Core::Status status = ResolveEntity(store, handle, entity); !status)
          return status;
        FieldActorComponent actor;
        actor.name = definition->name;
        actor.role = definition->role;
        actor.persistent = definition->persistent;
        actor.hasInteraction = definition->interaction.has_value();
        if (definition->interaction.has_value())
          actor.interaction = *definition->interaction;
        actor.steps = record.steps;
        registry.emplace<FieldActorComponent>(entity, std::move(actor));
        registry.emplace<FieldPositionComponent>(entity, FieldPositionComponent{record.x, record.y, record.facing});
        registry.emplace<FieldSceneTag>(entity);
      }
      {
        entt::entity entity = entt::null;
        if (Core::Status status = ResolveEntity(store, newLeaderEntity, entity); !status)
          return status;
        FieldActorComponent actor;
        actor.name = leaderDefinition->name;
        actor.role = leaderDefinition->role;
        actor.persistent = leaderDefinition->persistent;
        actor.hasInteraction = leaderDefinition->interaction.has_value();
        if (leaderDefinition->interaction.has_value())
          actor.interaction = *leaderDefinition->interaction;
        actor.steps = snapshot.leader.steps;
        registry.emplace<FieldActorComponent>(entity, std::move(actor));
        registry.emplace<FieldPositionComponent>(
          entity, FieldPositionComponent{snapshot.leader.x, snapshot.leader.y, snapshot.leader.facing});
        registry.emplace<FieldSceneTag>(entity);
      }
      for (const FieldObjectSnapshot& record : snapshot.objects)
      {
        const FieldObjectDefinition* definition = ObjectDefinition(record.id.Value());
        Sim::EntityID handle = newObjectEntities.at(record.id.Value());
        entt::entity entity = entt::null;
        if (Core::Status status = ResolveEntity(store, handle, entity); !status)
          return status;
        FieldObjectComponent object;
        object.name = definition->name;
        object.authoredBlocking = definition->blocking;
        object.persistent = definition->persistent;
        object.hasInteraction = definition->interaction.has_value();
        if (definition->interaction.has_value())
          object.interaction = *definition->interaction;
        registry.emplace<FieldObjectComponent>(entity, std::move(object));
        registry.emplace<FieldBlockingComponent>(entity, FieldBlockingComponent{record.solid});
        registry.emplace<FieldPositionComponent>(entity,
                                                 FieldPositionComponent{record.x, record.y, FieldDirection::South});
        registry.emplace<FieldSceneTag>(entity);
      }
    }
    catch (const std::exception&)
    {
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "field.allocation_failed",
                                 "Unable to allocate native field components during restore");
    }

    activePlace = snapshot.place.Value();
    const auto placeIterator = places.find(activePlace);
    if (placeIterator == places.end())
      return ValidationError("Field snapshot place identity is unknown");
    activePlaceDefinition = placeIterator->second;
    activeMap = FindMap(*world, activePlaceDefinition->map);
    if (activeMap == nullptr)
      return ValidationError("Field snapshot place map is unavailable");
    leaderEntity = newLeaderEntity;
    activeActors = std::move(newActorEntities);
    activeObjects = std::move(newObjectEntities);
    retainedActorLeftPlay.clear();
    for (const auto& [name, definition] : actors)
      if (definition->role == FieldActorRole::NPC && definition->persistent)
        retainedActorLeftPlay.emplace(name, false);
    for (const FieldPersistentActorSnapshot& record : snapshot.persistentActors)
      retainedActorLeftPlay[record.id.Value()] = record.leftPlay;
    retainedObjects.clear();
    for (const auto& [name, definition] : objects)
      if (definition->persistent)
        retainedObjects.emplace(name, RetainedObjectState{definition->blocking, false});
    for (const FieldPersistentObjectSnapshot& record : snapshot.persistentObjects)
      retainedObjects[record.id.Value()] = RetainedObjectState{record.solid, record.leftPlay};
    initialized = true;
    command = PendingCommand{};
    pendingInteraction.reset();
    return Core::Status::Ok();
  }
};
/// @endcond

Core::Status FieldPlaceID::Parse(std::string_view text, FieldPlaceID& out, const ContentLimits& limits)
{
  if (!Content::IsValidLocalToken(text, limits))
    return InvalidIdentityError(text);
  out = FieldPlaceID(std::string(text));
  return Core::Status::Ok();
}

Core::Status FieldMapID::Parse(std::string_view text, FieldMapID& out, const ContentLimits& limits)
{
  if (!Content::IsValidLocalToken(text, limits))
    return InvalidIdentityError(text);
  out = FieldMapID(std::string(text));
  return Core::Status::Ok();
}

Core::Status FieldActorID::Parse(std::string_view text, FieldActorID& out, const ContentLimits& limits)
{
  if (!Content::IsValidLocalToken(text, limits))
    return InvalidIdentityError(text);
  out = FieldActorID(std::string(text));
  return Core::Status::Ok();
}

Core::Status FieldObjectID::Parse(std::string_view text, FieldObjectID& out, const ContentLimits& limits)
{
  if (!Content::IsValidLocalToken(text, limits))
    return InvalidIdentityError(text);
  out = FieldObjectID(std::string(text));
  return Core::Status::Ok();
}

FieldRuntime::FieldRuntime(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

FieldRuntime::~FieldRuntime() = default;

Core::Status FieldRuntime::Create(const Content::ResolvedContent& resolved, const ContentID& worldID,
                                  Sim::Simulation& simulation, std::unique_ptr<FieldRuntime>& out)
{
  if (!worldID.Valid() || worldID.Family().Value() != Content::FieldWorldFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_identity",
                               "Field world identity must use family '" + std::string(Content::FieldWorldFamily) + "'");
  }
  const Content::ContentDefinition* definition = resolved.Find(worldID);
  const auto* world = definition == nullptr ? nullptr : std::get_if<FieldWorldDefinition>(definition);
  if (world == nullptr)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.missing_world",
                               "Resolved content has no active field world '" + worldID.Canonical() + "'");
  }
  auto impl = std::make_unique<Impl>();
  impl->resolved = &resolved;
  impl->world = world;
  impl->worldID = worldID;
  impl->simulation = &simulation;
  for (const FieldMapDefinition& map : world->maps)
    impl->maps.emplace(map.name, &map);
  for (const FieldPlaceDefinition& place : world->places)
    impl->places.emplace(place.name, &place);
  for (const FieldActorDefinition& actor : world->actors)
    if (!impl->actors.emplace(actor.name, &actor).second)
      return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_world",
                                 "Field actor '" + actor.name + "' is duplicated");
  for (const FieldObjectDefinition& object : world->objects)
    if (!impl->objects.emplace(object.name, &object).second)
      return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_world",
                                 "Field object '" + object.name + "' is duplicated");
  const auto leaderIterator = impl->actors.find(world->leader);
  if (leaderIterator == impl->actors.end() || leaderIterator->second->role != FieldActorRole::Leader)
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_world",
                               "Field world leader definition is missing");
  impl->leaderDefinition = leaderIterator->second;
  std::int64_t nextIndex = 1;
  for (const auto& [name, actor] : impl->actors)
  {
    (void)actor;
    impl->actorPayloadValues.emplace(name, nextIndex);
    impl->actorDefinitionByPayload.emplace(nextIndex, impl->actors.at(name));
    ++nextIndex;
  }
  nextIndex = 1;
  for (const auto& [name, object] : impl->objects)
  {
    (void)object;
    impl->objectPayloadValues.emplace(name, nextIndex);
    impl->objectDefinitionByPayload.emplace(nextIndex, impl->objects.at(name));
    ++nextIndex;
  }
  for (const auto& [name, actor] : impl->actors)
  {
    if (actor->interaction.has_value())
    {
      const Content::ContentDefinition* eventDefinition = resolved.Find(actor->interaction->target);
      const auto* event = eventDefinition == nullptr ? nullptr : std::get_if<Content::EventDefinition>(eventDefinition);
      if (event == nullptr || event->context != Content::EventContextKind::Actor)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_interaction",
                                   "Field actor '" + name +
                                     "' interaction must reference an active actor-scoped event definition");
      }
    }
    if (actor->role == FieldActorRole::NPC && actor->persistent)
      impl->retainedActorLeftPlay.emplace(name, false);
  }
  for (const auto& [name, object] : impl->objects)
  {
    if (object->interaction.has_value())
    {
      const Content::ContentDefinition* eventDefinition = resolved.Find(object->interaction->target);
      const auto* event = eventDefinition == nullptr ? nullptr : std::get_if<Content::EventDefinition>(eventDefinition);
      if (event == nullptr || event->context != Content::EventContextKind::Actor)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_interaction",
                                   "Field object '" + name +
                                     "' interaction must reference an active actor-scoped event definition");
      }
    }
    if (object->persistent)
      impl->retainedObjects.emplace(name, RetainedObjectState{object->blocking, false});
  }
  Impl* rawImpl = impl.get();
  if (Core::Status status =
        simulation.RegisterSystem(Sim::SimulationPhase::Simulate, "field-runtime",
                                  [rawImpl](Sim::SimulationContext& context) { return rawImpl->RunSystem(context); });
      !status)
    return status;
  out = std::unique_ptr<FieldRuntime>(new FieldRuntime(std::move(impl)));
  return Core::Status::Ok();
}

Core::Status FieldRuntime::PopulateInitialScene()
{
  if (impl_->initialized)
    return RefusedError("field.already_initialized", "Field runtime scene is already populated");
  if (impl_->leaderDefinition == nullptr)
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                               "Field world leader definition is unavailable");
  const FieldPlaceDefinition* place = nullptr;
  const auto placeIterator = impl_->places.find(impl_->world->startPlace);
  if (placeIterator != impl_->places.end())
    place = placeIterator->second;
  if (place == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_world",
                               "Field world start place is unavailable");
  impl_->activePlace = impl_->world->startPlace;
  impl_->activePlaceDefinition = place;
  impl_->activeMap = FindMap(*impl_->world, place->map);
  if (impl_->activeMap == nullptr)
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_world",
                               "Field world start place map is unavailable");
  Sim::EntityStore& store = Sim::Detail::SimulationAccess::Entities(*impl_->simulation);
  if (Core::Status status =
        impl_->SpawnActor(store, *impl_->leaderDefinition, impl_->world->startX, impl_->world->startY,
                          impl_->leaderDefinition->facing, 0, impl_->leaderEntity);
      !status)
    return status;
  if (Core::Status status = impl_->SpawnSceneContents(store); !status)
    return status;
  impl_->initialized = true;
  return Core::Status::Ok();
}

bool FieldRuntime::Initialized() const noexcept
{
  return impl_->initialized;
}

const ContentID& FieldRuntime::WorldID() const noexcept
{
  return impl_->worldID;
}

Core::Status FieldRuntime::PrepareMove(FieldDirection direction)
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  if (!ValidDirection(direction))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "field.invalid_direction",
                               "Field movement direction is invalid");
  }
  if (impl_->command.kind != CommandKind::None)
    return RefusedError("field.command_pending", "A field command is already pending for the next tick");
  impl_->lastMove = FieldMoveOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::Move;
  impl_->command.direction = direction;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::PrepareHandover(const FieldPlaceID& destination, std::int32_t x, std::int32_t y)
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::None)
    return RefusedError("field.command_pending", "A field command is already pending for the next tick");
  if (!destination.Valid() || impl_->places.find(destination.Value()) == impl_->places.end())
    return UnknownError("field.unknown_place", "Field handover destination place is unknown");
  if (destination.Value() == impl_->activePlace)
    return RefusedError("field.handover_same_place", "Field handover destination must differ from the active place");
  impl_->lastHandover = FieldHandoverOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::Handover;
  impl_->command.destination = destination;
  impl_->command.x = x;
  impl_->command.y = y;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::PrepareLeaveActor(const FieldActorID& actor)
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::None)
    return RefusedError("field.command_pending", "A field command is already pending for the next tick");
  if (!actor.Valid())
    return UnknownError("field.invalid_identity", "Field actor identity is invalid");
  if (impl_->leaderDefinition != nullptr && actor.Value() == impl_->leaderDefinition->name)
    return RefusedError("field.leader_cannot_leave", "The field leader cannot leave play");
  const auto definition = impl_->ActorDefinition(actor.Value());
  if (definition == nullptr)
    return UnknownError("field.unknown_actor", "Field actor identity is unknown");
  Sim::EntityID handle;
  if (Core::Status status = impl_->FindActiveActorEntity(actor.Value(), handle); !status)
    return status;
  impl_->lastRemoval = FieldRemovalOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::LeaveActor;
  impl_->command.actor = actor;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::PrepareLeaveObject(const FieldObjectID& object)
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  if (impl_->command.kind != CommandKind::None)
    return RefusedError("field.command_pending", "A field command is already pending for the next tick");
  if (!object.Valid())
    return UnknownError("field.invalid_identity", "Field object identity is invalid");
  if (impl_->ObjectDefinition(object.Value()) == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  Sim::EntityID handle;
  if (Core::Status status = impl_->FindActiveObjectEntity(object.Value(), handle); !status)
    return status;
  impl_->lastRemoval = FieldRemovalOutcome{};
  impl_->command = PendingCommand{};
  impl_->command.kind = CommandKind::LeaveObject;
  impl_->command.object = object;
  return Core::Status::Ok();
}

bool FieldRuntime::CommandPending() const noexcept
{
  return impl_->command.kind != CommandKind::None;
}

void FieldRuntime::SetPendingInteractionObservation(std::string_view kind, std::string_view target,
                                                    std::uint64_t context)
{
  impl_->pendingInteraction = InteractionObservation{std::string(kind), std::string(target), context};
}

bool FieldRuntime::HasPendingInteractionObservation() const noexcept
{
  return impl_->pendingInteraction.has_value();
}

void FieldRuntime::ClearPendingInteractionObservation() noexcept
{
  impl_->pendingInteraction.reset();
}

const FieldMoveOutcome& FieldRuntime::LastMoveOutcome() const noexcept
{
  return impl_->lastMove;
}

const FieldHandoverOutcome& FieldRuntime::LastHandoverOutcome() const noexcept
{
  return impl_->lastHandover;
}

const FieldRemovalOutcome& FieldRuntime::LastRemovalOutcome() const noexcept
{
  return impl_->lastRemoval;
}

Core::Status FieldRuntime::ActorEntity(const FieldActorID& actor, Sim::EntityID& out) const
{
  if (!actor.Valid())
    return UnknownError("field.invalid_identity", "Field actor identity is invalid");
  if (impl_->ActorDefinition(actor.Value()) == nullptr)
    return UnknownError("field.unknown_actor", "Field actor identity is unknown");
  return impl_->FindActiveActorEntity(actor.Value(), out);
}

Core::Status FieldRuntime::ObjectEntity(const FieldObjectID& object, Sim::EntityID& out) const
{
  if (!object.Valid())
    return UnknownError("field.invalid_identity", "Field object identity is invalid");
  if (impl_->ObjectDefinition(object.Value()) == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  return impl_->FindActiveObjectEntity(object.Value(), out);
}

Core::Status FieldRuntime::ActorInteraction(const FieldActorID& actor, Content::ContentID& eventID,
                                            Sim::EntityID& out) const
{
  if (!actor.Valid())
    return UnknownError("field.invalid_identity", "Field actor identity is invalid");
  const FieldActorDefinition* definition = impl_->ActorDefinition(actor.Value());
  if (definition == nullptr)
    return UnknownError("field.unknown_actor", "Field actor identity is unknown");
  if (!definition->interaction.has_value())
    return RefusedError("field.no_interaction", "Field actor has no authored interaction");
  if (Core::Status status = impl_->FindActiveActorEntity(actor.Value(), out); !status)
    return status;
  eventID = definition->interaction->target;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::ObjectInteraction(const FieldObjectID& object, Content::ContentID& eventID,
                                             Sim::EntityID& out) const
{
  if (!object.Valid())
    return UnknownError("field.invalid_identity", "Field object identity is invalid");
  const FieldObjectDefinition* definition = impl_->ObjectDefinition(object.Value());
  if (definition == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  if (!definition->interaction.has_value())
    return RefusedError("field.no_interaction", "Field object has no authored interaction");
  if (Core::Status status = impl_->FindActiveObjectEntity(object.Value(), out); !status)
    return status;
  eventID = definition->interaction->target;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::LeaderInfo(std::int32_t& x, std::int32_t& y, FieldDirection& facing,
                                      std::uint64_t& steps) const
{
  return impl_->LeaderState(x, y, facing, steps);
}

const std::string& FieldRuntime::ActivePlaceName() const noexcept
{
  return impl_->activePlace;
}

Core::Status FieldRuntime::ObjectSolid(std::string_view object, bool& out) const
{
  if (impl_->ObjectDefinition(object) == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  Sim::EntityID handle;
  if (Core::Status status = impl_->FindActiveObjectEntity(object, handle); !status)
    return status;
  entt::entity entity = entt::null;
  const Sim::EntityStore& constStore = impl_->simulation->Entities();
  if (Core::Status status = impl_->ResolveEntity(constStore, handle, entity); !status)
    return status;
  const entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(constStore);
  if (!registry.all_of<FieldBlockingComponent>(entity))
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                               "Field object entity is missing blocking component");
  out = registry.get<FieldBlockingComponent>(entity).solid;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::ObjectPresent(std::string_view object, bool& out) const
{
  if (impl_->ObjectDefinition(object) == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  out = impl_->activeObjects.find(std::string(object)) != impl_->activeObjects.end();
  return Core::Status::Ok();
}

Core::Status FieldRuntime::ActorPresent(std::string_view actor, bool& out) const
{
  if (impl_->ActorDefinition(actor) == nullptr)
    return UnknownError("field.unknown_actor", "Field actor identity is unknown");
  if (impl_->leaderDefinition != nullptr && actor == impl_->leaderDefinition->name)
  {
    out = impl_->initialized && impl_->simulation->Entities().IsAlive(impl_->leaderEntity);
    return Core::Status::Ok();
  }
  out = impl_->activeActors.find(std::string(actor)) != impl_->activeActors.end();
  return Core::Status::Ok();
}

Core::Status FieldRuntime::SetObjectSolid(std::string_view object, bool solid)
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  const FieldObjectDefinition* definition = impl_->ObjectDefinition(object);
  if (definition == nullptr)
    return UnknownError("field.unknown_object", "Field object identity is unknown");
  Sim::EntityID handle;
  if (Core::Status status = impl_->FindActiveObjectEntity(object, handle); !status)
    return status;
  entt::entity entity = entt::null;
  Sim::EntityStore& store = Sim::Detail::SimulationAccess::Entities(*impl_->simulation);
  if (Core::Status status = impl_->ResolveEntity(store, handle, entity); !status)
    return status;
  entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
  if (!registry.all_of<FieldObjectComponent, FieldBlockingComponent, FieldPositionComponent>(entity))
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                               "Field object entity is missing native components");
  FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
  if (solid && !blocking.solid)
  {
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    if (impl_->ActorAt(registry, position.x, position.y).has_value())
      return RefusedError("field.object_occupied", "Field object cannot become solid while an actor occupies its cell");
  }
  blocking.solid = solid;
  if (definition->persistent)
    impl_->retainedObjects[std::string(object)].solid = solid;
  return Core::Status::Ok();
}

Core::Status FieldRuntime::CaptureSnapshot(FieldSnapshot& out) const
{
  if (!impl_->initialized)
    return RefusedError("field.uninitialized", "Field runtime has no populated scene");
  std::int32_t leaderX = 0;
  std::int32_t leaderY = 0;
  FieldDirection facing = FieldDirection::South;
  std::uint64_t steps = 0;
  if (Core::Status status = impl_->LeaderState(leaderX, leaderY, facing, steps); !status)
    return status;
  FieldSnapshot snapshot;
  snapshot.version = FieldSnapshotVersion;
  snapshot.place = RestoreID<FieldPlaceID>(impl_->activePlace);
  snapshot.leader = FieldLeaderSnapshot{leaderX, leaderY, facing, steps};
  const Sim::EntityStore& store = impl_->simulation->Entities();
  const entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
  for (const auto& [name, handle] : impl_->activeActors)
  {
    entt::entity entity = entt::null;
    if (Core::Status status = impl_->ResolveEntity(store, handle, entity); !status)
      return status;
    if (!registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Active actor entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    snapshot.actors.push_back(
      FieldActorSnapshot{RestoreID<FieldActorID>(name), position.x, position.y, position.facing, actor.steps});
  }
  for (const auto& [name, handle] : impl_->activeObjects)
  {
    entt::entity entity = entt::null;
    if (Core::Status status = impl_->ResolveEntity(store, handle, entity); !status)
      return status;
    if (!registry.all_of<FieldBlockingComponent, FieldPositionComponent>(entity))
      return Core::Status::Error(Core::ErrorCategory::InternalDefect, "field.internal_defect",
                                 "Active object entity is missing native components");
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
    snapshot.objects.push_back(
      FieldObjectSnapshot{RestoreID<FieldObjectID>(name), position.x, position.y, blocking.solid});
  }
  for (const auto& [name, leftPlay] : impl_->retainedActorLeftPlay)
    snapshot.persistentActors.push_back(FieldPersistentActorSnapshot{RestoreID<FieldActorID>(name), leftPlay});
  for (const auto& [name, state] : impl_->retainedObjects)
    snapshot.persistentObjects.push_back(
      FieldPersistentObjectSnapshot{RestoreID<FieldObjectID>(name), state.solid, state.leftPlay});
  out = std::move(snapshot);
  return Core::Status::Ok();
}

Core::Status FieldRuntime::ValidateSnapshot(const FieldSnapshot& snapshot) const
{
  return impl_->ValidateSnapshotContent(snapshot);
}

Core::Status FieldRuntime::ValidateStoreSnapshot(const FieldSnapshot& snapshot,
                                                 const Sim::EntityStoreSnapshot& store) const
{
  if (Core::Status status = ValidateSnapshot(snapshot); !status)
    return status;
  std::set<std::pair<std::uint64_t, std::int64_t>> expected;
  const auto actorPayload = [this](const std::string& name) -> std::optional<std::int64_t>
  {
    const auto iterator = impl_->actorPayloadValues.find(name);
    return iterator == impl_->actorPayloadValues.end() ? std::nullopt : std::optional<std::int64_t>(iterator->second);
  };
  const auto objectPayload = [this](const std::string& name) -> std::optional<std::int64_t>
  {
    const auto iterator = impl_->objectPayloadValues.find(name);
    return iterator == impl_->objectPayloadValues.end() ? std::nullopt : std::optional<std::int64_t>(iterator->second);
  };
  const auto leaderPayload = actorPayload(impl_->leaderDefinition->name);
  if (!leaderPayload.has_value())
    return ValidationError("Field leader payload identity is unavailable");
  expected.emplace(FieldActorPayloadTag, *leaderPayload);
  for (const FieldActorSnapshot& record : snapshot.actors)
  {
    const auto payload = actorPayload(record.id.Value());
    if (!payload.has_value())
      return ValidationError("Field snapshot actor payload identity is unavailable");
    expected.emplace(FieldActorPayloadTag, *payload);
  }
  for (const FieldObjectSnapshot& record : snapshot.objects)
  {
    const auto payload = objectPayload(record.id.Value());
    if (!payload.has_value())
      return ValidationError("Field snapshot object payload identity is unavailable");
    expected.emplace(FieldObjectPayloadTag, *payload);
  }
  std::set<std::pair<std::uint64_t, std::int64_t>> actual;
  for (const Sim::EntitySnapshotRecord& record : store.records)
  {
    if (!record.payload.has_value())
      continue;
    const Sim::EntityPayload& payload = *record.payload;
    if (payload.tag != FieldActorPayloadTag && payload.tag != FieldObjectPayloadTag)
      continue;
    if (payload.tag == FieldActorPayloadTag &&
        impl_->actorDefinitionByPayload.find(payload.value) == impl_->actorDefinitionByPayload.end())
      return ValidationError("Field entity store contains an unknown actor payload");
    if (payload.tag == FieldObjectPayloadTag &&
        impl_->objectDefinitionByPayload.find(payload.value) == impl_->objectDefinitionByPayload.end())
      return ValidationError("Field entity store contains an unknown object payload");
    if (!actual.emplace(payload.tag, payload.value).second)
      return ValidationError("Field entity store contains duplicate field payload entities");
  }
  if (actual != expected)
    return ValidationError("Field entity store records do not match the field snapshot");
  return Core::Status::Ok();
}

Core::Status FieldRuntime::RestoreSnapshot(const FieldSnapshot& snapshot)
{
  if (Core::Status status = impl_->ValidateSnapshotContent(snapshot); !status)
    return status;
  if (Core::Status status = ValidateStoreSnapshot(snapshot, impl_->simulation->Entities().Capture()); !status)
    return status;
  return impl_->RestoreSnapshotContent(snapshot);
}

void FieldRuntime::AppendSemanticText(std::string& out) const
{
  out += "ct-field-state-v1\n";
  if (!impl_->initialized)
  {
    out += "initialized=0\n";
    return;
  }
  out += "initialized=1\n";
  out += "place=";
  Core::AppendCanonicalText(out, impl_->activePlace);
  out.push_back('\n');
  std::int32_t leaderX = 0;
  std::int32_t leaderY = 0;
  FieldDirection facing = FieldDirection::South;
  std::uint64_t steps = 0;
  if (impl_->LeaderState(leaderX, leaderY, facing, steps))
  {
    out += "leader=" + std::to_string(leaderX) + "," + std::to_string(leaderY) + "," + Content::ToString(facing) + "," +
           std::to_string(steps) + "\n";
  }
  const Sim::EntityStore& store = impl_->simulation->Entities();
  const entt::registry& registry = Sim::Detail::EntityStoreAccess::Registry(store);
  for (const auto& [name, handle] : impl_->activeActors)
  {
    entt::entity entity = entt::null;
    if (!impl_->ResolveEntity(store, handle, entity) ||
        !registry.all_of<FieldActorComponent, FieldPositionComponent>(entity))
      continue;
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldActorComponent& actor = registry.get<FieldActorComponent>(entity);
    out += "actor=";
    Core::AppendCanonicalText(out, name);
    out += ":" + std::to_string(position.x) + "," + std::to_string(position.y) + "," +
           Content::ToString(position.facing) + "," + std::to_string(actor.steps) + "\n";
  }
  for (const auto& [name, handle] : impl_->activeObjects)
  {
    entt::entity entity = entt::null;
    if (!impl_->ResolveEntity(store, handle, entity) ||
        !registry.all_of<FieldBlockingComponent, FieldPositionComponent>(entity))
      continue;
    const FieldPositionComponent& position = registry.get<FieldPositionComponent>(entity);
    const FieldBlockingComponent& blocking = registry.get<FieldBlockingComponent>(entity);
    out += "object=";
    Core::AppendCanonicalText(out, name);
    out +=
      ":" + std::to_string(position.x) + "," + std::to_string(position.y) + "," + (blocking.solid ? "1" : "0") + "\n";
  }
  for (const auto& [name, leftPlay] : impl_->retainedActorLeftPlay)
  {
    out += "retained_actor=";
    Core::AppendCanonicalText(out, name);
    out += leftPlay ? ":1\n" : ":0\n";
  }
  for (const auto& [name, state] : impl_->retainedObjects)
  {
    out += "retained_object=";
    Core::AppendCanonicalText(out, name);
    out += state.solid ? ":1:" : ":0:";
    out += state.leftPlay ? "1\n" : "0\n";
  }
}

std::uint64_t FieldRuntime::SemanticFingerprint() const
{
  std::string text;
  AppendSemanticText(text);
  return Core::FNV1a64(text);
}

} // namespace CT::Field
