#pragma once

#include <ct/content/field_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/// @brief Native field/world traversal, actor and object lifecycle and deterministic scene
/// handover services.
namespace ct::field
{

/// @brief Validated local place identity within an authored field world.
class FieldPlaceId final
{
public:
  /// @brief Constructs an invalid empty place identity.
  FieldPlaceId() = default;
  /// @brief Parses one lowercase local place token.
  [[nodiscard]] static core::Status parse(std::string_view text, FieldPlaceId& out,
                                          const content::ContentLimits& limits = {});
  /// @brief Reports whether this identity is valid.
  [[nodiscard]] bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the local token text.
  [[nodiscard]] const std::string& value() const noexcept { return value_; }
  friend auto operator<=>(const FieldPlaceId&, const FieldPlaceId&) = default;

private:
  explicit FieldPlaceId(std::string value) : value_(std::move(value)) {}
  std::string value_{};
};

/// @brief Validated local map identity within an authored field world.
class FieldMapId final
{
public:
  /// @brief Constructs an invalid empty map identity.
  FieldMapId() = default;
  /// @brief Parses one lowercase local map token.
  [[nodiscard]] static core::Status parse(std::string_view text, FieldMapId& out,
                                          const content::ContentLimits& limits = {});
  /// @brief Reports whether this identity is valid.
  [[nodiscard]] bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the local token text.
  [[nodiscard]] const std::string& value() const noexcept { return value_; }
  friend auto operator<=>(const FieldMapId&, const FieldMapId&) = default;

private:
  explicit FieldMapId(std::string value) : value_(std::move(value)) {}
  std::string value_{};
};

/// @brief Validated local actor identity within an authored field world.
class FieldActorId final
{
public:
  /// @brief Constructs an invalid empty actor identity.
  FieldActorId() = default;
  /// @brief Parses one lowercase local actor token.
  [[nodiscard]] static core::Status parse(std::string_view text, FieldActorId& out,
                                          const content::ContentLimits& limits = {});
  /// @brief Reports whether this identity is valid.
  [[nodiscard]] bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the local token text.
  [[nodiscard]] const std::string& value() const noexcept { return value_; }
  friend auto operator<=>(const FieldActorId&, const FieldActorId&) = default;

private:
  explicit FieldActorId(std::string value) : value_(std::move(value)) {}
  std::string value_{};
};

/// @brief Validated local object identity within an authored field world.
class FieldObjectId final
{
public:
  /// @brief Constructs an invalid empty object identity.
  FieldObjectId() = default;
  /// @brief Parses one lowercase local object token.
  [[nodiscard]] static core::Status parse(std::string_view text, FieldObjectId& out,
                                          const content::ContentLimits& limits = {});
  /// @brief Reports whether this identity is valid.
  [[nodiscard]] bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the local token text.
  [[nodiscard]] const std::string& value() const noexcept { return value_; }
  friend auto operator<=>(const FieldObjectId&, const FieldObjectId&) = default;

private:
  explicit FieldObjectId(std::string value) : value_(std::move(value)) {}
  std::string value_{};
};

/// @brief Result of one deterministic movement request.
struct FieldMoveOutcome final
{
  /// True when the leader changed cell or transitioned through a connection.
  bool moved{false};
  /// True when movement crossed a connection and completed a scene handover.
  bool transitioned{false};
  /// Stable outcome token such as `"moved"`, `"transitioned"`, `"blocked_tile"`,
  /// `"blocked_actor"`, `"blocked_object"` or `"blocked_boundary"`.
  std::string reason{};
  /// Active place after the request.
  FieldPlaceId place{};
  /// Leader x coordinate after the request.
  std::int32_t x{0};
  /// Leader y coordinate after the request.
  std::int32_t y{0};
  /// Leader facing after the request.
  content::FieldDirection facing{content::FieldDirection::south};
  /// Leader successful movement count after the request.
  std::uint64_t steps{0};

  friend bool operator==(const FieldMoveOutcome&, const FieldMoveOutcome&) = default;
};

/// @brief Result of one explicit scene handover request.
struct FieldHandoverOutcome final
{
  /// True when the handover completed.
  bool transitioned{false};
  /// Stable outcome token `"handover"` on success or a blocked reason token on refusal.
  std::string reason{};
  /// Source place at request time.
  FieldPlaceId source{};
  /// Requested or resulting destination place.
  FieldPlaceId destination{};
  /// Leader x coordinate after the request.
  std::int32_t x{0};
  /// Leader y coordinate after the request.
  std::int32_t y{0};

  friend bool operator==(const FieldHandoverOutcome&, const FieldHandoverOutcome&) = default;
};

/// @brief Result of one actor or object leave-play request.
struct FieldRemovalOutcome final
{
  /// True when the entity left play and its runtime handle was invalidated.
  bool removed{false};
  /// Stable outcome token such as `"removed"` or `"not_present"`.
  std::string reason{};

  friend bool operator==(const FieldRemovalOutcome&, const FieldRemovalOutcome&) = default;
};

/// @brief Result of an accepted field interaction turn.
struct FieldInteractionOutcome final
{
  /// True when the interaction event context was submitted and its turn advanced.
  bool accepted{false};
  /// Stable outcome token such as `"accepted"`.
  std::string reason{};
  /// Submitted host execution context identity.
  std::uint64_t context{0};

  friend bool operator==(const FieldInteractionOutcome&, const FieldInteractionOutcome&) = default;
};

/// @brief Semantic leader state in a field snapshot.
struct FieldLeaderSnapshot final
{
  /// Leader x coordinate.
  std::int32_t x{0};
  /// Leader y coordinate.
  std::int32_t y{0};
  /// Leader facing direction.
  content::FieldDirection facing{content::FieldDirection::south};
  /// Leader successful movement count.
  std::uint64_t steps{0};

  friend bool operator==(const FieldLeaderSnapshot&, const FieldLeaderSnapshot&) = default;
};

/// @brief Semantic active non-leader actor state in the current scene.
struct FieldActorSnapshot final
{
  /// Actor local identity.
  FieldActorId id{};
  /// Actor x coordinate.
  std::int32_t x{0};
  /// Actor y coordinate.
  std::int32_t y{0};
  /// Actor facing direction.
  content::FieldDirection facing{content::FieldDirection::south};
  /// Actor successful movement count.
  std::uint64_t steps{0};

  friend bool operator==(const FieldActorSnapshot&, const FieldActorSnapshot&) = default;
};

/// @brief Semantic active object state in the current scene.
struct FieldObjectSnapshot final
{
  /// Object local identity.
  FieldObjectId id{};
  /// Object x coordinate.
  std::int32_t x{0};
  /// Object y coordinate.
  std::int32_t y{0};
  /// Current solid state.
  bool solid{true};

  friend bool operator==(const FieldObjectSnapshot&, const FieldObjectSnapshot&) = default;
};

/// @brief Retained lifecycle state of a persistent non-leader actor.
struct FieldPersistentActorSnapshot final
{
  /// Actor local identity.
  FieldActorId id{};
  /// Whether the actor left play and must not respawn in later scenes.
  bool left_play{false};

  friend bool operator==(const FieldPersistentActorSnapshot&, const FieldPersistentActorSnapshot&) = default;
};

/// @brief Retained mutable state of a persistent object.
struct FieldPersistentObjectSnapshot final
{
  /// Object local identity.
  FieldObjectId id{};
  /// Retained solid state used when the object is instantiated.
  bool solid{true};
  /// Whether the object left play and must not respawn in later scenes.
  bool left_play{false};

  friend bool operator==(const FieldPersistentObjectSnapshot&, const FieldPersistentObjectSnapshot&) = default;
};

/// @brief Current canonical field snapshot format version.
inline constexpr std::uint32_t kFieldSnapshotVersion = 1u;

/// @brief Semantic field state suitable for in-memory session snapshot verification.
///
/// Contains active place, leader placement and progress, active scene actor/object state and
/// retained persistent actor/object state in canonical identity order. Runtime handles,
/// owner tokens, EnTT storage, raw component data and script continuations are excluded.
struct FieldSnapshot final
{
  /// Snapshot format version; must equal `kFieldSnapshotVersion` for restore.
  std::uint32_t version{kFieldSnapshotVersion};
  /// Active place local identity.
  FieldPlaceId place{};
  /// Leader state.
  FieldLeaderSnapshot leader{};
  /// Active non-leader actors in deterministic identity order.
  std::vector<FieldActorSnapshot> actors{};
  /// Active objects in deterministic identity order.
  std::vector<FieldObjectSnapshot> objects{};
  /// Retained persistent non-leader actor records in deterministic identity order.
  std::vector<FieldPersistentActorSnapshot> persistent_actors{};
  /// Retained persistent object records in deterministic identity order.
  std::vector<FieldPersistentObjectSnapshot> persistent_objects{};

  friend bool operator==(const FieldSnapshot&, const FieldSnapshot&) = default;
};

/// @brief Owns native field world runtime state and simulation system for one session.
///
/// The runtime owns no mutable global state and is not thread-safe. Authored definitions
/// are read from immutable resolved content retained by reference; runtime entities live
/// in the owning simulation entity store. The leader, active non-leader actors and active
/// objects use typed EnTT components and views through the internal entity-store access
/// boundary. Persistent actors and objects retain only explicit semantic state across
/// scene handover; scene-local entities are destroyed and recreated with new handles.
class FieldRuntime final
{
public:
  FieldRuntime(const FieldRuntime&) = delete;
  FieldRuntime& operator=(const FieldRuntime&) = delete;
  FieldRuntime(FieldRuntime&&) = delete;
  FieldRuntime& operator=(FieldRuntime&&) = delete;
  /// @brief Destroys runtime state; live field entities remain owned by the simulation.
  ~FieldRuntime();

  /// @brief Validates an authored field world, prevalidates interaction bindings and
  /// registers the native field system on the owning simulation.
  ///
  /// Registration must occur before simulation initialization. The scene is not
  /// populated until `populate_initial_scene()` is called after simulation initialization.
  [[nodiscard]] static core::Status create(const content::ResolvedContent& resolved, const content::ContentId& world_id,
                                           sim::Simulation& simulation, std::unique_ptr<FieldRuntime>& out);

  /// @brief Populates the authored initial place and leader after simulation initialization.
  [[nodiscard]] core::Status populate_initial_scene();
  /// @brief Reports whether the initial scene has been populated.
  [[nodiscard]] bool initialized() const noexcept;
  /// @brief Returns the field-world content identity.
  [[nodiscard]] const content::ContentId& world_id() const noexcept;

  /// @brief Queues one deterministic movement command for the next simulation tick.
  [[nodiscard]] core::Status prepare_move(content::FieldDirection direction);
  /// @brief Validates and queues one explicit handover command for the next tick.
  [[nodiscard]] core::Status prepare_handover(const FieldPlaceId& destination, std::int32_t x, std::int32_t y);
  /// @brief Validates and queues one actor leave-play command for the next tick.
  [[nodiscard]] core::Status prepare_leave_actor(const FieldActorId& actor);
  /// @brief Validates and queues one object leave-play command for the next tick.
  [[nodiscard]] core::Status prepare_leave_object(const FieldObjectId& object);
  /// @brief Reports whether a field command is pending execution.
  [[nodiscard]] bool command_pending() const noexcept;

  /// @brief Associates a bounded diagnostic interaction observation with the next tick.
  ///
  /// The observation is emitted by the field system before event execution and cleared
  /// after the tick. It has no semantic effect.
  void set_pending_interaction_observation(std::string_view kind, std::string_view target, std::uint64_t context);
  /// @brief Reports whether an interaction observation is pending.
  [[nodiscard]] bool has_pending_interaction_observation() const noexcept;
  /// @brief Clears an unrecorded interaction observation.
  void clear_pending_interaction_observation() noexcept;

  /// @brief Returns the last movement outcome; updated when a movement command executes.
  [[nodiscard]] const FieldMoveOutcome& last_move_outcome() const noexcept;
  /// @brief Returns the last handover outcome; updated when a handover executes.
  [[nodiscard]] const FieldHandoverOutcome& last_handover_outcome() const noexcept;
  /// @brief Returns the last leave-play outcome; updated when a leave command executes.
  [[nodiscard]] const FieldRemovalOutcome& last_removal_outcome() const noexcept;

  /// @brief Resolves a live non-leader actor identity to its runtime handle.
  [[nodiscard]] core::Status actor_entity(const FieldActorId& actor, sim::EntityId& out) const;
  /// @brief Resolves a live active object identity to its runtime handle.
  [[nodiscard]] core::Status object_entity(const FieldObjectId& object, sim::EntityId& out) const;
  /// @brief Resolves an active actor and its authored interaction event definition.
  ///
  /// Returns validation/`field.unknown_actor`, `field.actor_not_present` or
  /// refused/`field.no_interaction` without mutation.
  [[nodiscard]] core::Status actor_interaction(const FieldActorId& actor, content::ContentId& event_id,
                                               sim::EntityId& out) const;
  /// @brief Resolves an active object and its authored interaction event definition.
  ///
  /// Returns validation/`field.unknown_object`, `field.object_not_present` or
  /// refused/`field.no_interaction` without mutation.
  [[nodiscard]] core::Status object_interaction(const FieldObjectId& object, content::ContentId& event_id,
                                                sim::EntityId& out) const;
  /// @brief Reads leader position, facing and movement count.
  [[nodiscard]] core::Status leader_info(std::int32_t& x, std::int32_t& y, content::FieldDirection& facing,
                                         std::uint64_t& steps) const;
  /// @brief Returns the active place token, or empty when uninitialized.
  [[nodiscard]] const std::string& active_place_name() const noexcept;
  /// @brief Reads an active object's solid state by local name.
  [[nodiscard]] core::Status object_solid(std::string_view object, bool& out) const;
  /// @brief Reports whether an object definition is active in the current scene.
  [[nodiscard]] core::Status object_present(std::string_view object, bool& out) const;
  /// @brief Reports whether an actor is active in the current scene.
  [[nodiscard]] core::Status actor_present(std::string_view actor, bool& out) const;
  /// @brief Mutates an active object's solid state, rejecting occupation by any actor.
  [[nodiscard]] core::Status set_object_solid(std::string_view object, bool solid);

  /// @brief Captures canonical semantic field state.
  [[nodiscard]] core::Status capture_snapshot(FieldSnapshot& out) const;
  /// @brief Validates a field snapshot against immutable world definitions.
  [[nodiscard]] core::Status validate_snapshot(const FieldSnapshot& snapshot) const;
  /// @brief Validates that an entity-store snapshot contains exactly the field entities
  /// implied by a field snapshot.
  [[nodiscard]] core::Status validate_store_snapshot(const FieldSnapshot& snapshot,
                                                     const sim::EntityStoreSnapshot& store) const;
  /// @brief Reattaches typed components to restored entities after simulation restore.
  ///
  /// Call only after the owning simulation has restored the matching entity-store snapshot
  /// and after `validate_snapshot()` and `validate_store_snapshot()` succeeded.
  [[nodiscard]] core::Status restore_snapshot(const FieldSnapshot& snapshot);
  /// @brief Appends canonical semantic state text for session fingerprints.
  void append_semantic_text(std::string& out) const;
  /// @brief Returns the FNV-1a 64-bit fingerprint of canonical semantic field state.
  [[nodiscard]] std::uint64_t semantic_fingerprint() const;

private:
  struct Impl;
  explicit FieldRuntime(std::unique_ptr<Impl> impl) noexcept;
  std::unique_ptr<Impl> impl_;
};

} // namespace ct::field
