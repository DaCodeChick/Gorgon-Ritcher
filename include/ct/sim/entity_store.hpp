#pragma once

#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

/// @brief Deterministic simulation services for Gorgon Ritcher.
namespace ct::sim
{

/// @brief Internal implementation types not part of the public simulation API.
namespace detail
{
class EntityStoreAccess;
struct EntityStoreState;
} // namespace detail

/// @brief Mask selecting the 20-bit EnTT entity index (`0xFFFFF` = 1,048,575 indices).
///
/// EnTT's default 32-bit `entt::entity` uses a 20-bit index mask and 12-bit version mask;
/// these limits are verified by static assertions in the simulation implementation.
inline constexpr std::uint32_t kEntityIndexMask = 0xFFFFFu;
/// @brief Mask selecting the 12-bit EnTT version/generation field (`0xFFF`).
inline constexpr std::uint32_t kEntityVersionMask = 0xFFFu;
/// @brief Bit position of the EnTT version field inside an entity representation.
inline constexpr std::uint32_t kEntityVersionShift = 20u;
/// @brief Number of usable generation values before EnTT wraps to generation zero.
///
/// EnTT's successor operation skips version `0xFFF`, so an index cycles through 4,095
/// generation values (`0..0xFFE`). Stale-handle protection from generations is finite;
/// runtime owner tokens and restoration epochs are separate validity layers.
inline constexpr std::uint32_t kEntityGenerationPeriod = 4095u;
/// @brief Maximum number of live entities in one store (the 20-bit index capacity).
inline constexpr std::size_t kEntityCapacity = static_cast<std::size_t>(kEntityIndexMask);

/// @brief Current canonical entity snapshot format version.
inline constexpr std::uint32_t kEntitySnapshotVersion = 1u;

/// @brief Engine-owned runtime entity handle.
///
/// An `EntityId` combines the underlying EnTT entity bits with a private runtime owner
/// token and restoration epoch. The token rejects handles from another store; the epoch
/// rejects handles invalidated by snapshot restore. Neither the token nor the epoch is
/// semantic state, snapshot data or fingerprint input. The opaque EnTT bits are an
/// implementation detail and are never a persistent save, content or network identity.
/// Default-constructed handles are invalid. Equality compares all handle fields.
class EntityId final
{
public:
  /// @brief Constructs an invalid handle.
  constexpr EntityId() noexcept = default;

  /// @brief Reports whether this handle has an owner token and non-sentinel entity bits.
  /// @return True for any handle issued by a store, including handles later invalidated
  /// by destruction or restoration; only the owning store can decide liveness.
  [[nodiscard]] constexpr bool valid() const noexcept
  {
    return owner_token_ != 0 && entity_bits_ != kInvalidEntityBits;
  }
  /// @brief Returns the 20-bit EnTT index component of this handle.
  /// @return Index in `[0, kEntityIndexMask]`; not meaningful for an invalid handle.
  [[nodiscard]] constexpr std::uint32_t index() const noexcept { return entity_bits_ & kEntityIndexMask; }
  /// @brief Returns the 12-bit EnTT generation component of this handle.
  /// @return Generation in `[0, kEntityVersionMask]`; wraps after the finite period.
  [[nodiscard]] constexpr std::uint32_t generation() const noexcept
  {
    return (entity_bits_ >> kEntityVersionShift) & kEntityVersionMask;
  }

  friend bool operator==(EntityId, EntityId) = default;

private:
  static constexpr std::uint32_t kInvalidEntityBits = 0xFFFFFFFFu;

  constexpr EntityId(std::uint64_t owner_token, std::uint64_t restore_epoch, std::uint32_t entity_bits) noexcept
      : owner_token_(owner_token), restore_epoch_(restore_epoch), entity_bits_(entity_bits)
  {
  }

  std::uint64_t owner_token_{0};
  std::uint64_t restore_epoch_{0};
  std::uint32_t entity_bits_{kInvalidEntityBits};

  friend class EntityStore;
  friend class detail::EntityStoreAccess;
};

/// @brief Synthetic component used to exercise entity storage and state capture.
/// @note This is a synthetic test component, not a gameplay or persistence schema.
struct EntityPayload final
{
  /// Synthetic payload tag.
  std::uint64_t tag{0};
  /// Synthetic signed payload value.
  std::int64_t value{0};

  friend bool operator==(const EntityPayload&, const EntityPayload&) = default;
};

/// @brief Canonical semantic entity record: payload presence/value in live order.
///
/// Runtime handles, owner tokens, restoration epochs, EnTT indices and EnTT versions are
/// deliberately excluded so equivalent semantic states in different stores compare equal.
struct EntitySnapshotRecord final
{
  /// Present when the entity carries a synthetic payload component.
  std::optional<EntityPayload> payload{};

  friend bool operator==(const EntitySnapshotRecord&, const EntitySnapshotRecord&) = default;
};

/// @brief Canonical semantic snapshot of one entity store.
struct EntityStoreSnapshot final
{
  /// Format version; must equal `kEntitySnapshotVersion` for restore.
  std::uint32_t version{kEntitySnapshotVersion};
  /// Payload records in deterministic live order.
  std::vector<EntitySnapshotRecord> records{};

  friend bool operator==(const EntityStoreSnapshot&, const EntityStoreSnapshot&) = default;
};

/// @brief EnTT-backed runtime entity store with deterministic live order.
///
/// EnTT owns allocation, destruction, validity and component storage; live handles are
/// also tracked in an explicit vector so enumeration order is deterministic, creation
/// appends and destruction performs O(1) swap-remove with the last live handle.
/// Runtime handles carry a per-store owner token and restore epoch; handles from another
/// store or issued before a restore are rejected. The store is move-only, is not
/// thread-safe, and does not provide transactional rollback if allocation fails.
class EntityStore final
{
public:
  /// @brief Constructs an empty store with a fresh runtime owner token.
  /// @throws std::bad_alloc If internal state allocation fails.
  EntityStore();
  /// @brief Destroys the store and all live entities and components.
  ~EntityStore();

  EntityStore(const EntityStore&) = delete;
  EntityStore& operator=(const EntityStore&) = delete;
  /// @brief Moves the store, transferring ownership of handles and internal state.
  EntityStore(EntityStore&&) noexcept;
  /// @brief Move-assigns the store; prior handles of the target are discarded.
  EntityStore& operator=(EntityStore&&) noexcept;

  /// @brief Creates a live entity with no payload component.
  /// @param out Receives the new handle only on success.
  /// @return Status::ok(); resource_exhausted/`entity.capacity_exhausted` when the 20-bit
  /// index capacity is full; internal_defect/`entity.store_unavailable` for a moved-from
  /// store. Allocation failure propagates as fail-stop (no guarantee of rollback).
  [[nodiscard]] core::Status create(EntityId& out);
  /// @brief Destroys a live entity and removes its payload component.
  /// @param id Handle to destroy; must be valid, owned by this store, from the current
  /// restore epoch and live.
  /// @return Status::ok(); validation/`entity.invalid_handle`, `entity.foreign_handle` or
  /// `entity.stale_handle` as appropriate; internal_defect if live-order invariants break.
  [[nodiscard]] core::Status destroy(EntityId id);
  /// @brief Tests whether a handle is currently live in this store.
  /// @param id Handle to test; foreign, stale and invalid handles return false.
  /// @return True only for a live entity owned by this store in the current epoch.
  [[nodiscard]] bool is_alive(EntityId id) const noexcept;
  /// @brief Returns the number of live entities.
  [[nodiscard]] std::size_t alive_count() const noexcept;
  /// @brief Returns live handles in deterministic live order.
  /// @return Span valid until the next non-const operation or store destruction.
  [[nodiscard]] std::span<const EntityId> alive_entities() const noexcept;

  /// @brief Inserts or replaces the synthetic payload component of a live entity.
  /// @param id Live handle owned by this store.
  /// @param payload Payload value to store.
  /// @return Status::ok() or the handle validation error described for `destroy()`.
  /// @note Allocation failure propagates as fail-stop; no rollback is guaranteed.
  [[nodiscard]] core::Status set_payload(EntityId id, EntityPayload payload);
  /// @brief Reads the synthetic payload component of a live entity.
  /// @param id Live handle owned by this store.
  /// @param out Receives the payload only on success; unchanged on error.
  /// @return Status::ok(); handle validation errors; validation/`entity.missing_payload`
  /// when the entity has no payload component.
  [[nodiscard]] core::Status get_payload(EntityId id, EntityPayload& out) const;
  /// @brief Removes the synthetic payload component of a live entity.
  /// @param id Live handle owned by this store.
  /// @return Status::ok(); handle validation errors; validation/`entity.missing_payload`
  /// when no payload component exists.
  [[nodiscard]] core::Status remove_payload(EntityId id);
  /// @brief Tests whether a live entity currently has a payload component.
  /// @param id Handle to test; invalid, foreign, stale or payload-less entities return false.
  [[nodiscard]] bool has_payload(EntityId id) const noexcept;

  /// @brief Captures canonical payload records in deterministic live order.
  /// @return Snapshot excluding handles, owner tokens, epochs and EnTT bits.
  /// @note Allocates memory proportional to the live entity count.
  [[nodiscard]] EntityStoreSnapshot capture() const;
  /// @brief Validates snapshot format version and capacity without mutating the store.
  /// @param snapshot Candidate snapshot.
  /// @return Status::ok(); validation/`entity.invalid_snapshot` for an unsupported version
  /// or records exceeding `kEntityCapacity`.
  [[nodiscard]] core::Status validate_snapshot(const EntityStoreSnapshot& snapshot) const;
  /// @brief Replaces store contents from a canonical snapshot.
  /// @param snapshot Snapshot to restore; validated before mutation.
  /// @return Status::ok(); validation/`entity.invalid_snapshot` without mutation when the
  /// snapshot is invalid; internal_defect/`entity.store_unavailable` for a moved-from store.
  /// @post On success the restoration epoch advances, invalidating every handle issued
  /// before the restore, and the rebuilt live order matches snapshot record order.
  /// @note Allocation failure during rebuilding propagates and may leave partial
  /// fail-stop state; callers must discard the affected store rather than assume rollback.
  [[nodiscard]] core::Status restore(const EntityStoreSnapshot& snapshot);

private:
  [[nodiscard]] core::Status validate_handle(EntityId id) const noexcept;

  std::unique_ptr<detail::EntityStoreState> impl_;

  friend class detail::EntityStoreAccess;
};

} // namespace ct::sim
