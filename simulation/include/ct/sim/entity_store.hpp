#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <ct/core/status.hpp>

namespace ct::sim
{

namespace detail
{
class EntityStoreAccess;
struct EntityStoreState;
}  // namespace detail

// EnTT default entt::entity representation limits (32-bit entity:
// 20-bit index mask 0xFFFFF = 1,048,575 usable indices; 12-bit version mask
// 0xFFF). EnTT's successor operation skips version 0xFFF, so an index cycles
// through 4,095 generation values (0..0xFFE) before wrapping to 0; stale-handle
// protection is finite and restoration epochs/owner tokens are separate layers.
inline constexpr std::uint32_t kEntityIndexMask = 0xFFFFFu;
inline constexpr std::uint32_t kEntityVersionMask = 0xFFFu;
inline constexpr std::uint32_t kEntityVersionShift = 20u;
inline constexpr std::uint32_t kEntityGenerationPeriod = 4095u;
inline constexpr std::size_t kEntityCapacity = static_cast<std::size_t>(kEntityIndexMask);

inline constexpr std::uint32_t kEntitySnapshotVersion = 1u;

// Engine-owned runtime handle. Runtime ownership token and restoration epoch
// reject cross-store and pre-restore handles without becoming semantic state,
// snapshot data or fingerprint input. The opaque entity bits wrap the EnTT
// entity representation and are not a persistent save or content identity.
class EntityId final
{
public:
  EntityId() noexcept = default;

  [[nodiscard]] bool valid() const noexcept
  {
    return owner_token_ != 0 && entity_bits_ != kInvalidEntityBits;
  }
  [[nodiscard]] std::uint32_t index() const noexcept
  {
    return entity_bits_ & kEntityIndexMask;
  }
  [[nodiscard]] std::uint32_t generation() const noexcept
  {
    return (entity_bits_ >> kEntityVersionShift) & kEntityVersionMask;
  }

  friend bool operator==(EntityId, EntityId) = default;

private:
  static constexpr std::uint32_t kInvalidEntityBits = 0xFFFFFFFFu;

  EntityId(std::uint64_t owner_token, std::uint64_t restore_epoch,
           std::uint32_t entity_bits) noexcept
      : owner_token_(owner_token), restore_epoch_(restore_epoch), entity_bits_(entity_bits)
  {
  }

  std::uint64_t owner_token_{0};
  std::uint64_t restore_epoch_{0};
  std::uint32_t entity_bits_{kInvalidEntityBits};

  friend class EntityStore;
  friend class detail::EntityStoreAccess;
};

// M2 synthetic component used only for foundational entity/state verification.
// It is not a gameplay schema.
struct EntityPayload final
{
  std::uint64_t tag{0};
  std::int64_t value{0};

  friend bool operator==(const EntityPayload&, const EntityPayload&) = default;
};

// Canonical semantic entity record: payload presence/value in deterministic
// live order. Runtime handles, owner tokens, restoration epochs, EnTT indices and
// EnTT versions are deliberately excluded.
struct EntitySnapshotRecord final
{
  std::optional<EntityPayload> payload{};

  friend bool operator==(const EntitySnapshotRecord&, const EntitySnapshotRecord&) = default;
};

struct EntityStoreSnapshot final
{
  std::uint32_t version{kEntitySnapshotVersion};
  std::vector<EntitySnapshotRecord> records{};

  friend bool operator==(const EntityStoreSnapshot&, const EntityStoreSnapshot&) = default;
};

class EntityStore final
{
public:
  EntityStore();
  ~EntityStore();

  EntityStore(const EntityStore&) = delete;
  EntityStore& operator=(const EntityStore&) = delete;
  EntityStore(EntityStore&&) noexcept;
  EntityStore& operator=(EntityStore&&) noexcept;

  [[nodiscard]] core::Status create(EntityId& out);
  [[nodiscard]] core::Status destroy(EntityId id);
  [[nodiscard]] bool is_alive(EntityId id) const noexcept;
  [[nodiscard]] std::size_t alive_count() const noexcept;
  [[nodiscard]] std::span<const EntityId> alive_entities() const noexcept;

  [[nodiscard]] core::Status set_payload(EntityId id, EntityPayload payload);
  [[nodiscard]] core::Status get_payload(EntityId id, EntityPayload& out) const;
  [[nodiscard]] core::Status remove_payload(EntityId id);
  [[nodiscard]] bool has_payload(EntityId id) const noexcept;

  [[nodiscard]] EntityStoreSnapshot capture() const;
  [[nodiscard]] core::Status validate_snapshot(const EntityStoreSnapshot& snapshot) const;
  [[nodiscard]] core::Status restore(const EntityStoreSnapshot& snapshot);

private:
  [[nodiscard]] core::Status validate_handle(EntityId id) const noexcept;

  std::unique_ptr<detail::EntityStoreState> impl_;

  friend class detail::EntityStoreAccess;
};

}  // namespace ct::sim
