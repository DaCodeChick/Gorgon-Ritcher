#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gorgon/core/status.hpp>

namespace ct::sim
{

struct EntityId final
{
  std::uint32_t index{0};
  std::uint32_t generation{0};

  [[nodiscard]] bool valid() const noexcept { return generation != 0; }
  friend bool operator==(EntityId, EntityId) = default;
  friend auto operator<=>(EntityId, EntityId) = default;
};

// M2 synthetic component used only for foundational entity/state verification.
// It is not a gameplay schema.
struct EntityPayload final
{
  std::uint64_t tag{0};
  std::int64_t value{0};

  friend bool operator==(const EntityPayload&, const EntityPayload&) = default;
};

struct EntityStoreOptions final
{
  std::uint32_t max_generation{0xFFFFFFFFu};

  friend bool operator==(const EntityStoreOptions&, const EntityStoreOptions&) = default;
};

struct EntitySlotSnapshot final
{
  std::uint32_t generation{0};
  bool alive{false};
  bool exhausted{false};
  std::optional<EntityPayload> payload{};

  friend bool operator==(const EntitySlotSnapshot&, const EntitySlotSnapshot&) = default;
};

struct EntityStoreSnapshot final
{
  EntityStoreOptions options{};
  std::vector<EntitySlotSnapshot> slots{};

  friend bool operator==(const EntityStoreSnapshot&, const EntityStoreSnapshot&) = default;
};

class EntityStore final
{
public:
  explicit EntityStore(EntityStoreOptions options = {});
  ~EntityStore();

  EntityStore(const EntityStore&) = delete;
  EntityStore& operator=(const EntityStore&) = delete;
  EntityStore(EntityStore&&) noexcept;
  EntityStore& operator=(EntityStore&&) noexcept;

  [[nodiscard]] core::Status create(EntityId& out);
  [[nodiscard]] core::Status destroy(EntityId id);
  [[nodiscard]] bool is_alive(EntityId id) const noexcept;
  [[nodiscard]] std::size_t alive_count() const noexcept;
  [[nodiscard]] std::vector<EntityId> alive_entities() const;

  [[nodiscard]] core::Status set_payload(EntityId id, EntityPayload payload);
  [[nodiscard]] core::Status get_payload(EntityId id, EntityPayload& out) const;
  [[nodiscard]] core::Status remove_payload(EntityId id);
  [[nodiscard]] bool has_payload(EntityId id) const noexcept;

  [[nodiscard]] EntityStoreSnapshot capture() const;
  [[nodiscard]] core::Status validate_snapshot(const EntityStoreSnapshot& snapshot) const;
  [[nodiscard]] core::Status restore(const EntityStoreSnapshot& snapshot);
  [[nodiscard]] EntityStoreOptions options() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ct::sim
