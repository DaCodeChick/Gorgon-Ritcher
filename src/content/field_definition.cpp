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

namespace ct::content
{

namespace
{

core::Status field_error(std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, "content.invalid_field_definition", std::move(message));
}

core::Status limit_error(std::string_view what, std::size_t count, std::size_t limit)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                             "Field content exceeds " + std::string(what) + ": " + std::to_string(count) +
                               " declared, limit " + std::to_string(limit));
}

core::Status check_identity_family(const ContentId& id)
{
  if (!id.valid())
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  if (id.family().value() != kFieldWorldFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' must use family '" +
                                 std::string(kFieldWorldFamily) + "'");
  }
  return core::Status::ok();
}

bool valid_name(std::string_view name, const ContentLimits& limits)
{
  return detail::valid_lower_token(name, false) && name.size() <= limits.max_local_name_length;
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

const FieldMapDefinition* find_map(const std::vector<FieldMapDefinition>& maps, std::string_view name)
{
  for (const FieldMapDefinition& map : maps)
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
  const std::string& row = map.rows[static_cast<std::size_t>(y)];
  return field_tile_passable(row[static_cast<std::size_t>(x)]);
}

core::Status validate_reference(const ContentReference& reference, const ContentLimits& limits)
{
  if (!detail::reference_shape_valid(reference, limits) ||
      reference.expected_family.value() != kEventDefinitionFamily ||
      reference.target.family().value() != kEventDefinitionFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Field interaction reference must target family 'event.definition'");
  }
  return core::Status::ok();
}

core::Status validate_world(const FieldWorldDefinition& world, const ContentLimits& limits)
{
  core::Status status = validate_content_label(world.label, limits);
  if (!status)
    return status;
  status = validate_content_description(world.description, limits);
  if (!status)
    return status;
  if (!valid_name(world.leader, limits))
    return field_error("World leader name is not a valid local field token");
  if (world.maps.size() > limits.max_field_maps)
    return limit_error("field maps", world.maps.size(), limits.max_field_maps);
  if (world.places.size() > limits.max_field_places)
    return limit_error("field places", world.places.size(), limits.max_field_places);
  if (world.actors.size() + world.objects.size() > limits.max_field_entities)
    return limit_error("field actors and objects", world.actors.size() + world.objects.size(),
                       limits.max_field_entities);

  std::set<std::string> map_names;
  for (const FieldMapDefinition& map : world.maps)
  {
    if (!valid_name(map.name, limits))
      return field_error("Field map name is not a valid local field token");
    if (!map_names.insert(map.name).second)
      return field_error("Field map '" + map.name + "' is declared more than once");
    status = validate_content_label(map.label, limits);
    if (!status)
      return status;
    if (map.width <= 0 || map.height <= 0 || static_cast<std::size_t>(map.width) > limits.max_field_width ||
        static_cast<std::size_t>(map.height) > limits.max_field_height)
    {
      return field_error("Field map '" + map.name + "' dimensions must be positive and within configured limits");
    }
    const std::int64_t cells = static_cast<std::int64_t>(map.width) * static_cast<std::int64_t>(map.height);
    if (static_cast<std::size_t>(cells) > limits.max_field_cells)
      return limit_error("field map cells", static_cast<std::size_t>(cells), limits.max_field_cells);
    if (map.rows.size() != static_cast<std::size_t>(map.height))
      return field_error("Field map '" + map.name + "' row count does not match declared height");
    for (const std::string& row : map.rows)
    {
      if (row.size() != static_cast<std::size_t>(map.width))
        return field_error("Field map '" + map.name + "' row width does not match declared width");
      for (const char tile : row)
        if (tile != '.' && tile != '+' && tile != '#' && tile != '~')
          return field_error("Field map '" + map.name + "' contains an unsupported tile character");
    }
  }

  std::map<std::string, const FieldPlaceDefinition*> place_by_name;
  for (const FieldPlaceDefinition& place : world.places)
  {
    if (!valid_name(place.name, limits))
      return field_error("Field place name is not a valid local field token");
    if (!place_by_name.emplace(place.name, &place).second)
      return field_error("Field place '" + place.name + "' is declared more than once");
    status = validate_content_label(place.label, limits);
    if (!status)
      return status;
    if (!valid_name(place.map, limits) || map_names.find(place.map) == map_names.end())
      return field_error("Field place '" + place.name + "' references unknown map '" + place.map + "'");
  }

  for (const FieldPlaceDefinition& place : world.places)
  {
    const FieldMapDefinition* source_map = find_map(world.maps, place.map);
    if (source_map == nullptr)
      return field_error("Field place '" + place.name + "' map is unavailable");
    std::set<std::pair<std::int32_t, std::int32_t>> sources;
    for (const FieldConnection& connection : place.connections)
    {
      if (!passable_at(*source_map, connection.from_x, connection.from_y))
      {
        return field_error("Field place '" + place.name +
                           "' connection source must reference a passable cell of its map");
      }
      if (!sources.emplace(connection.from_x, connection.from_y).second)
        return field_error("Field place '" + place.name + "' has more than one connection from one cell");
      const auto target_iterator = place_by_name.find(connection.target_place);
      if (target_iterator == place_by_name.end())
        return field_error("Field place '" + place.name + "' connection targets unknown place '" +
                           connection.target_place + "'");
      const FieldMapDefinition* target_map = find_map(world.maps, target_iterator->second->map);
      if (target_map == nullptr || !passable_at(*target_map, connection.to_x, connection.to_y))
      {
        return field_error("Field place '" + place.name +
                           "' connection destination must reference a passable cell of the target place map");
      }
    }
  }

  const auto start_place = place_by_name.find(world.start_place);
  if (start_place == place_by_name.end())
    return field_error("Field world start place '" + world.start_place + "' is not declared");
  const FieldMapDefinition* start_map = find_map(world.maps, start_place->second->map);
  if (start_map == nullptr || !passable_at(*start_map, world.start_x, world.start_y))
    return field_error("Field world start cell must reference a passable cell of the start place map");

  std::set<std::string> entity_names;
  std::set<std::pair<std::string, std::pair<std::int32_t, std::int32_t>>> occupied;
  occupied.emplace(world.start_place, std::make_pair(world.start_x, world.start_y));
  const FieldActorDefinition* leader_definition = nullptr;
  for (const FieldActorDefinition& actor : world.actors)
  {
    if (!valid_name(actor.name, limits))
      return field_error("Field actor name is not a valid local field token");
    if (!entity_names.insert(actor.name).second)
      return field_error("Field actor or object '" + actor.name + "' is declared more than once");
    status = validate_content_label(actor.label, limits);
    if (!status)
      return status;
    if (!valid_direction(actor.facing))
      return field_error("Field actor '" + actor.name + "' has an invalid facing direction");
    if (actor.interaction.has_value())
    {
      status = validate_reference(*actor.interaction, limits);
      if (!status)
        return status;
    }
    if (actor.role == FieldActorRole::leader)
    {
      if (leader_definition != nullptr)
        return field_error("Field world declares more than one leader actor");
      leader_definition = &actor;
      if (!actor.persistent)
        return field_error("Field leader actor must be persistent");
      if (actor.has_position || !actor.place.empty())
        return field_error("Field leader actor must not declare a scene placement");
      continue;
    }
    if (actor.role != FieldActorRole::npc)
      return field_error("Field actor '" + actor.name + "' has an invalid role");
    if (!actor.has_position || actor.place.empty())
      return field_error("Field non-player actor '" + actor.name + "' requires a place and position");
    const auto place_iterator = place_by_name.find(actor.place);
    if (place_iterator == place_by_name.end())
      return field_error("Field actor '" + actor.name + "' references unknown place '" + actor.place + "'");
    const FieldMapDefinition* map = find_map(world.maps, place_iterator->second->map);
    if (map == nullptr || !passable_at(*map, actor.x, actor.y))
      return field_error("Field actor '" + actor.name + "' placement must be a passable cell of its place map");
    if (!occupied.emplace(actor.place, std::make_pair(actor.x, actor.y)).second)
      return field_error("Field actor '" + actor.name + "' placement overlaps another placement or the start cell");
  }
  if (leader_definition == nullptr || world.leader != leader_definition->name)
    return field_error("Field world leader must reference the unique leader actor definition");

  for (const FieldObjectDefinition& object : world.objects)
  {
    if (!valid_name(object.name, limits))
      return field_error("Field object name is not a valid local field token");
    if (!entity_names.insert(object.name).second)
      return field_error("Field actor or object '" + object.name + "' is declared more than once");
    status = validate_content_label(object.label, limits);
    if (!status)
      return status;
    if (object.interaction.has_value())
    {
      status = validate_reference(*object.interaction, limits);
      if (!status)
        return status;
    }
    const auto place_iterator = place_by_name.find(object.place);
    if (place_iterator == place_by_name.end())
      return field_error("Field object '" + object.name + "' references unknown place '" + object.place + "'");
    const FieldMapDefinition* map = find_map(world.maps, place_iterator->second->map);
    if (map == nullptr || !passable_at(*map, object.x, object.y))
      return field_error("Field object '" + object.name + "' placement must be a passable cell of its place map");
    if (!occupied.emplace(object.place, std::make_pair(object.x, object.y)).second)
      return field_error("Field object '" + object.name + "' placement overlaps another placement or the start cell");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(FieldDirection direction) noexcept
{
  switch (direction)
  {
    case FieldDirection::north:
      return "north";
    case FieldDirection::east:
      return "east";
    case FieldDirection::south:
      return "south";
    case FieldDirection::west:
      return "west";
  }
  return "north";
}

std::optional<FieldDirection> field_direction_from_token(std::string_view token) noexcept
{
  if (token == "north")
    return FieldDirection::north;
  if (token == "east")
    return FieldDirection::east;
  if (token == "south")
    return FieldDirection::south;
  if (token == "west")
    return FieldDirection::west;
  return std::nullopt;
}

const char* to_string(FieldActorRole role) noexcept
{
  switch (role)
  {
    case FieldActorRole::leader:
      return "leader";
    case FieldActorRole::npc:
      return "npc";
  }
  return "npc";
}

std::optional<FieldActorRole> field_actor_role_from_token(std::string_view token) noexcept
{
  if (token == "leader")
    return FieldActorRole::leader;
  if (token == "npc")
    return FieldActorRole::npc;
  return std::nullopt;
}

void normalize_field_world_definition(FieldWorldDefinition& world)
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
                if (first.from_y != second.from_y)
                  return first.from_y < second.from_y;
                if (first.from_x != second.from_x)
                  return first.from_x < second.from_x;
                if (first.target_place != second.target_place)
                  return first.target_place < second.target_place;
                if (first.to_y != second.to_y)
                  return first.to_y < second.to_y;
                return first.to_x < second.to_x;
              });
  }
  std::sort(world.actors.begin(), world.actors.end(),
            [](const FieldActorDefinition& first, const FieldActorDefinition& second)
            { return first.name < second.name; });
  std::sort(world.objects.begin(), world.objects.end(),
            [](const FieldObjectDefinition& first, const FieldObjectDefinition& second)
            { return first.name < second.name; });
}

core::Status validate_field_world_payload(const FieldWorldDefinition& payload, const ContentLimits& limits)
{
  return validate_world(payload, limits);
}

core::Status validate_new_field_world_definition(const FieldWorldDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id);
  if (!identity_status)
    return identity_status;
  return validate_world(definition, limits);
}

} // namespace ct::content
