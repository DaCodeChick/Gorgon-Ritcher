#include "content_text.hpp"

#include <ct/content/definition.hpp>
#include <ct/content/field_definition.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace CT::Content
{

namespace
{

Core::Status FieldError(std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_field_definition", std::move(message));
}

Core::Status LimitError(std::string_view what, std::size_t count, std::size_t limit)
{
  return Detail::ContentLimitError("Field", what, count, limit);
}

bool ValidName(std::string_view name, const ContentLimits& limits)
{
  return IsValidLocalToken(name, limits);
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

const FieldMapDefinition* FindMap(const std::vector<FieldMapDefinition>& maps, std::string_view name)
{
  for (const FieldMapDefinition& map : maps)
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
  const std::string& row = map.rows[static_cast<std::size_t>(y)];
  return FieldTilePassable(row[static_cast<std::size_t>(x)]);
}

Core::Status ValidateReference(const ContentReference& reference, const ContentLimits& limits)
{
  if (!Detail::ReferenceShapeValid(reference, limits) || reference.expectedFamily.Value() != EventDefinitionFamily ||
      reference.target.Family().Value() != EventDefinitionFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Field interaction reference must target family 'event.definition'");
  }
  return Core::Status::Ok();
}

Core::Status ValidateWorld(const FieldWorldDefinition& world, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(world.label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(world.description, limits);
  if (!status)
    return status;
  if (!ValidName(world.leader, limits))
    return FieldError("World leader name is not a valid local field token");
  if (world.maps.size() > limits.maxFieldMaps)
    return LimitError("field maps", world.maps.size(), limits.maxFieldMaps);
  if (world.places.size() > limits.maxFieldPlaces)
    return LimitError("field places", world.places.size(), limits.maxFieldPlaces);
  if (world.actors.size() + world.objects.size() > limits.maxFieldEntities)
    return LimitError("field actors and objects", world.actors.size() + world.objects.size(), limits.maxFieldEntities);

  std::set<std::string> mapNames;
  for (const FieldMapDefinition& map : world.maps)
  {
    if (!ValidName(map.name, limits))
      return FieldError("Field map name is not a valid local field token");
    if (!mapNames.insert(map.name).second)
      return FieldError("Field map '" + map.name + "' is declared more than once");
    status = ValidateContentLabel(map.label, limits);
    if (!status)
      return status;
    if (map.width <= 0 || map.height <= 0 || static_cast<std::size_t>(map.width) > limits.maxFieldWidth ||
        static_cast<std::size_t>(map.height) > limits.maxFieldHeight)
    {
      return FieldError("Field map '" + map.name + "' dimensions must be positive and within configured limits");
    }
    const std::int64_t cells = static_cast<std::int64_t>(map.width) * static_cast<std::int64_t>(map.height);
    if (static_cast<std::size_t>(cells) > limits.maxFieldCells)
      return LimitError("field map cells", static_cast<std::size_t>(cells), limits.maxFieldCells);
    if (map.rows.size() != static_cast<std::size_t>(map.height))
      return FieldError("Field map '" + map.name + "' row count does not match declared height");
    for (const std::string& row : map.rows)
    {
      if (row.size() != static_cast<std::size_t>(map.width))
        return FieldError("Field map '" + map.name + "' row width does not match declared width");
      for (const char tile : row)
        if (tile != '.' && tile != '+' && tile != '#' && tile != '~')
          return FieldError("Field map '" + map.name + "' contains an unsupported tile character");
    }
  }

  std::map<std::string, const FieldPlaceDefinition*> placeByName;
  for (const FieldPlaceDefinition& place : world.places)
  {
    if (!ValidName(place.name, limits))
      return FieldError("Field place name is not a valid local field token");
    if (!placeByName.emplace(place.name, &place).second)
      return FieldError("Field place '" + place.name + "' is declared more than once");
    status = ValidateContentLabel(place.label, limits);
    if (!status)
      return status;
    if (!ValidName(place.map, limits) || mapNames.find(place.map) == mapNames.end())
      return FieldError("Field place '" + place.name + "' references unknown map '" + place.map + "'");
  }

  for (const FieldPlaceDefinition& place : world.places)
  {
    const FieldMapDefinition* sourceMap = FindMap(world.maps, place.map);
    if (sourceMap == nullptr)
      return FieldError("Field place '" + place.name + "' map is unavailable");
    std::set<std::pair<std::int32_t, std::int32_t>> sources;
    for (const FieldConnection& connection : place.connections)
    {
      if (!PassableAt(*sourceMap, connection.fromX, connection.fromY))
      {
        return FieldError("Field place '" + place.name +
                          "' connection source must reference a passable cell of its map");
      }
      if (!sources.emplace(connection.fromX, connection.fromY).second)
        return FieldError("Field place '" + place.name + "' has more than one connection from one cell");
      const auto targetIterator = placeByName.find(connection.targetPlace);
      if (targetIterator == placeByName.end())
        return FieldError("Field place '" + place.name + "' connection targets unknown place '" +
                          connection.targetPlace + "'");
      const FieldMapDefinition* targetMap = FindMap(world.maps, targetIterator->second->map);
      if (targetMap == nullptr || !PassableAt(*targetMap, connection.toX, connection.toY))
      {
        return FieldError("Field place '" + place.name +
                          "' connection destination must reference a passable cell of the target place map");
      }
    }
  }

  const auto startPlace = placeByName.find(world.startPlace);
  if (startPlace == placeByName.end())
    return FieldError("Field world start place '" + world.startPlace + "' is not declared");
  const FieldMapDefinition* startMap = FindMap(world.maps, startPlace->second->map);
  if (startMap == nullptr || !PassableAt(*startMap, world.startX, world.startY))
    return FieldError("Field world start cell must reference a passable cell of the start place map");

  std::set<std::string> entityNames;
  std::set<std::pair<std::string, std::pair<std::int32_t, std::int32_t>>> occupied;
  occupied.emplace(world.startPlace, std::make_pair(world.startX, world.startY));
  const FieldActorDefinition* leaderDefinition = nullptr;
  for (const FieldActorDefinition& actor : world.actors)
  {
    if (!ValidName(actor.name, limits))
      return FieldError("Field actor name is not a valid local field token");
    if (!entityNames.insert(actor.name).second)
      return FieldError("Field actor or object '" + actor.name + "' is declared more than once");
    status = ValidateContentLabel(actor.label, limits);
    if (!status)
      return status;
    if (!ValidDirection(actor.facing))
      return FieldError("Field actor '" + actor.name + "' has an invalid facing direction");
    if (actor.interaction.has_value())
    {
      status = ValidateReference(*actor.interaction, limits);
      if (!status)
        return status;
    }
    if (actor.role == FieldActorRole::Leader)
    {
      if (leaderDefinition != nullptr)
        return FieldError("Field world declares more than one leader actor");
      leaderDefinition = &actor;
      if (!actor.persistent)
        return FieldError("Field leader actor must be persistent");
      if (actor.hasPosition || !actor.place.empty())
        return FieldError("Field leader actor must not declare a scene placement");
      continue;
    }
    if (actor.role != FieldActorRole::NPC)
      return FieldError("Field actor '" + actor.name + "' has an invalid role");
    if (!actor.hasPosition || actor.place.empty())
      return FieldError("Field non-player actor '" + actor.name + "' requires a place and position");
    const auto placeIterator = placeByName.find(actor.place);
    if (placeIterator == placeByName.end())
      return FieldError("Field actor '" + actor.name + "' references unknown place '" + actor.place + "'");
    const FieldMapDefinition* map = FindMap(world.maps, placeIterator->second->map);
    if (map == nullptr || !PassableAt(*map, actor.x, actor.y))
      return FieldError("Field actor '" + actor.name + "' placement must be a passable cell of its place map");
    if (!occupied.emplace(actor.place, std::make_pair(actor.x, actor.y)).second)
      return FieldError("Field actor '" + actor.name + "' placement overlaps another placement or the start cell");
  }
  if (leaderDefinition == nullptr || world.leader != leaderDefinition->name)
    return FieldError("Field world leader must reference the unique leader actor definition");

  for (const FieldObjectDefinition& object : world.objects)
  {
    if (!ValidName(object.name, limits))
      return FieldError("Field object name is not a valid local field token");
    if (!entityNames.insert(object.name).second)
      return FieldError("Field actor or object '" + object.name + "' is declared more than once");
    status = ValidateContentLabel(object.label, limits);
    if (!status)
      return status;
    if (object.interaction.has_value())
    {
      status = ValidateReference(*object.interaction, limits);
      if (!status)
        return status;
    }
    const auto placeIterator = placeByName.find(object.place);
    if (placeIterator == placeByName.end())
      return FieldError("Field object '" + object.name + "' references unknown place '" + object.place + "'");
    const FieldMapDefinition* map = FindMap(world.maps, placeIterator->second->map);
    if (map == nullptr || !PassableAt(*map, object.x, object.y))
      return FieldError("Field object '" + object.name + "' placement must be a passable cell of its place map");
    if (!occupied.emplace(object.place, std::make_pair(object.x, object.y)).second)
      return FieldError("Field object '" + object.name + "' placement overlaps another placement or the start cell");
  }
  return Core::Status::Ok();
}

} // namespace

const char* ToString(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::North:
      return "north";
    case FieldDirection::East:
      return "east";
    case FieldDirection::South:
      return "south";
    case FieldDirection::West:
      return "west";
  }
  return "north";
}

std::optional<FieldDirection> FieldDirectionFromToken(std::string_view token) noexcept
{
  if (token == "north")
    return FieldDirection::North;
  if (token == "east")
    return FieldDirection::East;
  if (token == "south")
    return FieldDirection::South;
  if (token == "west")
    return FieldDirection::West;
  return std::nullopt;
}

const char* ToString(FieldActorRole role) noexcept
{
  switch (role)
  {
    case FieldActorRole::Leader:
      return "leader";
    case FieldActorRole::NPC:
      return "npc";
  }
  return "npc";
}

std::optional<FieldActorRole> FieldActorRoleFromToken(std::string_view token) noexcept
{
  if (token == "leader")
    return FieldActorRole::Leader;
  if (token == "npc")
    return FieldActorRole::NPC;
  return std::nullopt;
}

void NormalizeFieldWorldDefinition(FieldWorldDefinition& world)
{
  std::sort(world.maps.begin(), world.maps.end(),
            [](const FieldMapDefinition& first, const FieldMapDefinition& second) { return first.name < second.name; });
  std::sort(world.places.begin(), world.places.end(),
            [](const FieldPlaceDefinition& first, const FieldPlaceDefinition& second)
            { return first.name < second.name; });
  for (FieldPlaceDefinition& place : world.places)
  {
    std::sort(place.connections.begin(), place.connections.end(),
              [](const FieldConnection& first, const FieldConnection& second)
              {
                if (first.fromY != second.fromY)
                  return first.fromY < second.fromY;
                if (first.fromX != second.fromX)
                  return first.fromX < second.fromX;
                if (first.targetPlace != second.targetPlace)
                  return first.targetPlace < second.targetPlace;
                if (first.toY != second.toY)
                  return first.toY < second.toY;
                return first.toX < second.toX;
              });
  }
  std::sort(world.actors.begin(), world.actors.end(),
            [](const FieldActorDefinition& first, const FieldActorDefinition& second)
            { return first.name < second.name; });
  std::sort(world.objects.begin(), world.objects.end(),
            [](const FieldObjectDefinition& first, const FieldObjectDefinition& second)
            { return first.name < second.name; });
}

Core::Status ValidateFieldWorldPayload(const FieldWorldDefinition& payload, const ContentLimits& limits)
{
  return ValidateWorld(payload, limits);
}

Core::Status ValidateNewFieldWorldDefinition(const FieldWorldDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, FieldWorldFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateWorld(definition, limits);
}

} // namespace CT::Content
