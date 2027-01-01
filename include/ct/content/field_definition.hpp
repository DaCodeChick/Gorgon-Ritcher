#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Authored spatial world, place, map, actor and object definitions.
namespace ct::content
{

/// @brief Canonical family name for authored spatial world definitions.
inline constexpr std::string_view kFieldWorldFamily = "field.world";

/// @brief Cardinal movement direction used by authored placement and movement policies.
enum class FieldDirection : std::uint8_t
{
  /// Negative y direction.
  north,
  /// Positive x direction.
  east,
  /// Positive y direction.
  south,
  /// Negative x direction.
  west,
};

/// @brief Returns the canonical lowercase direction token.
[[nodiscard]] const char* to_string(FieldDirection direction) noexcept;
/// @brief Parses a direction token from authored content.
[[nodiscard]] std::optional<FieldDirection> field_direction_from_token(std::string_view token) noexcept;

/// @brief Reports whether an authored map tile permits ordinary traversal.
///
/// `.` and `+` are open floor cells; `#` and `~` are impassable cells. Traversal policy
/// may apply additional object and actor occupancy constraints at runtime.
[[nodiscard]] constexpr bool field_tile_passable(char tile) noexcept
{
  return tile == '.' || tile == '+';
}

/// @brief Role of an authored field actor.
enum class FieldActorRole : std::uint8_t
{
  /// Controllable session leader.
  leader,
  /// Scene-local or persistent non-player actor.
  npc,
};

/// @brief Returns the canonical lowercase actor role token.
[[nodiscard]] const char* to_string(FieldActorRole role) noexcept;
/// @brief Parses an actor role token from authored content.
[[nodiscard]] std::optional<FieldActorRole> field_actor_role_from_token(std::string_view token) noexcept;

/// @brief Directed place connection from an occupied cell to a destination place cell.
///
/// Connections are explicit one-way authored edges. The source and destination cells must
/// exist in their respective place maps and be open floor cells. Multiple connections may
/// share a destination, but a source cell has at most one outgoing connection.
struct FieldConnection final
{
  /// Source x coordinate in the owning place map.
  std::int32_t from_x{0};
  /// Source y coordinate in the owning place map.
  std::int32_t from_y{0};
  /// Local name of the destination place.
  std::string target_place{};
  /// Destination x coordinate in the destination place map.
  std::int32_t to_x{0};
  /// Destination y coordinate in the destination place map.
  std::int32_t to_y{0};

  friend bool operator==(const FieldConnection&, const FieldConnection&) = default;
};

/// @brief Authored rectangular map geometry referenced by a field place.
///
/// Coordinates are zero-based integer cells with x increasing east and y increasing
/// south. Width, height and cell count are bounded by explicit content limits rather than
/// by any historical hardware layout.
struct FieldMapDefinition final
{
  /// Local map name, unique within the world.
  std::string name{};
  /// Non-empty display label.
  std::string label{};
  /// Number of cells along the x axis.
  std::int32_t width{0};
  /// Number of cells along the y axis.
  std::int32_t height{0};
  /// Authored rows; exactly `height` strings of `width` ASCII tile characters.
  std::vector<std::string> rows{};

  friend bool operator==(const FieldMapDefinition&, const FieldMapDefinition&) = default;
};

/// @brief Authored place combining a map reference with outgoing connections.
struct FieldPlaceDefinition final
{
  /// Local place name, unique within the world.
  std::string name{};
  /// Non-empty display label.
  std::string label{};
  /// Local name of the referenced map definition.
  std::string map{};
  /// Directed connections from source cells in this place.
  std::vector<FieldConnection> connections{};

  friend bool operator==(const FieldPlaceDefinition&, const FieldPlaceDefinition&) = default;
};

/// @brief Authored actor declaration and initial scene placement.
struct FieldActorDefinition final
{
  /// Local actor name, unique across actors and objects in the world.
  std::string name{};
  /// Non-empty display label.
  std::string label{};
  /// Controllable leader or non-player actor.
  FieldActorRole role{FieldActorRole::npc};
  /// Whether semantic state is retained across scene handovers.
  bool persistent{false};
  /// Local place name for a non-player actor; empty for the leader.
  std::string place{};
  /// Whether explicit initial coordinates are present; false only for the leader.
  bool has_position{false};
  /// Initial x coordinate when `has_position` is true.
  std::int32_t x{0};
  /// Initial y coordinate when `has_position` is true.
  std::int32_t y{0};
  /// Initial facing direction for instantiated scene entities.
  FieldDirection facing{FieldDirection::south};
  /// Optional typed reference to an actor-scoped interaction event definition.
  std::optional<ContentReference> interaction{};

  friend bool operator==(const FieldActorDefinition&, const FieldActorDefinition&) = default;
};

/// @brief Authored interactive object declaration and initial scene placement.
struct FieldObjectDefinition final
{
  /// Local object name, unique across actors and objects in the world.
  std::string name{};
  /// Non-empty display label.
  std::string label{};
  /// Local place name containing the object.
  std::string place{};
  /// Initial x coordinate.
  std::int32_t x{0};
  /// Initial y coordinate.
  std::int32_t y{0};
  /// Initial solid state blocking actor movement.
  bool blocking{true};
  /// Whether mutable solid state is retained across scene handovers.
  bool persistent{false};
  /// Optional typed reference to an actor-scoped interaction event definition.
  std::optional<ContentReference> interaction{};

  friend bool operator==(const FieldObjectDefinition&, const FieldObjectDefinition&) = default;
};

/// @brief A complete authored spatial world definition.
///
/// The identity must use family `field.world`. Local map, place, actor and object names are
/// independent of runtime entity handles and storage layout. Placement, connectivity,
/// map geometry and optional interaction references are validated structurally here;
/// reference resolution verifies event targets and visibility.
struct FieldWorldDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty display label.
  std::string label{};
  /// Optional bounded description.
  std::string description{};
  /// Local place where the leader initially appears.
  std::string start_place{};
  /// Initial leader x coordinate.
  std::int32_t start_x{0};
  /// Initial leader y coordinate.
  std::int32_t start_y{0};
  /// Local actor name of the unique leader definition.
  std::string leader{};
  /// Authored map definitions.
  std::vector<FieldMapDefinition> maps{};
  /// Authored place definitions.
  std::vector<FieldPlaceDefinition> places{};
  /// Authored actor definitions.
  std::vector<FieldActorDefinition> actors{};
  /// Authored object definitions.
  std::vector<FieldObjectDefinition> objects{};

  friend bool operator==(const FieldWorldDefinition&, const FieldWorldDefinition&) = default;
};

/// @brief Canonicalizes unordered authored world collections in place.
/// @param world World definition to normalize; rows preserve authored row order.
void normalize_field_world_definition(FieldWorldDefinition& world);

/// @brief Validates field-world payload fields independent of identity/family.
[[nodiscard]] core::Status validate_field_world_payload(const FieldWorldDefinition& payload,
                                                        const ContentLimits& limits = {});

/// @brief Validates a brand-new field-world definition including identity/family.
[[nodiscard]] core::Status validate_new_field_world_definition(const FieldWorldDefinition& definition,
                                                               const ContentLimits& limits = {});

} // namespace ct::content
