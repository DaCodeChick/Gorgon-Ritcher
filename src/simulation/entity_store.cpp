#include "entity_store_internal.hpp"

#include <ct/sim/entity_store.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <entt/entt.hpp>
#include <memory>
#include <utility>

namespace CT::Sim
{

static_assert(sizeof(entt::entity) == 4u, "EnTT entity representation must remain 32-bit");
static_assert(std::popcount(EntityIndexMask) == EntityVersionShift);
static_assert(entt::entt_traits<entt::entity>::entity_mask == EntityIndexMask);
static_assert(entt::entt_traits<entt::entity>::version_mask == EntityVersionMask);
static_assert(static_cast<std::uint32_t>(
                entt::entt_traits<entt::entity>::to_integral(static_cast<entt::entity>(entt::null))) == 0xFFFFFFFFu);

EntityStore::EntityStore() : impl_(std::make_unique<Detail::EntityStoreState>()) {}

EntityStore::~EntityStore() = default;
EntityStore::EntityStore(EntityStore&&) noexcept = default;
EntityStore& EntityStore::operator=(EntityStore&&) noexcept = default;

Core::Status EntityStore::ValidateHandle(EntityID id) const noexcept
{
  if (!impl_)
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "entity.store_unavailable",
                               "Entity store is not available");
  if (!id.Valid())
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.invalid_handle", "Entity handle is invalid");
  if (id.ownerToken_ != impl_->ownerToken)
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.foreign_handle",
                               "Entity handle belongs to a different entity store");
  if (id.restoreEpoch_ != impl_->restoreEpoch)
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.stale_handle",
                               "Entity handle was invalidated by snapshot restoration");
  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  if (!impl_->registry.valid(entity))
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.stale_handle",
                               "Entity handle is stale or no longer alive");
  return Core::Status::Ok();
}

Core::Status EntityStore::Create(EntityID& out)
{
  if (!impl_)
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "entity.store_unavailable",
                               "Entity store is not available");
  if (impl_->orderedLive.size() >= EntityCapacity)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "entity.capacity_exhausted",
                               "EnTT entity index capacity is exhausted");

  const entt::entity entity = impl_->registry.create();
  const EntityID id{impl_->ownerToken, impl_->restoreEpoch, static_cast<std::uint32_t>(entt::to_integral(entity))};
  const std::size_t position = impl_->orderedLive.size();
  impl_->registry.emplace<Detail::LivePosition>(entity, Detail::LivePosition{position});
  impl_->orderedLive.push_back(id);
  out = id;
  return Core::Status::Ok();
}

Core::Status EntityStore::Destroy(EntityID id)
{
  const Core::Status validation = ValidateHandle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  const std::size_t position = impl_->registry.get<Detail::LivePosition>(entity).index;
  if (position >= impl_->orderedLive.size() || !(impl_->orderedLive[position] == id))
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "entity.internal_inconsistency",
                               "Entity live-order invariant is inconsistent");

  const std::size_t last = impl_->orderedLive.size() - 1u;
  if (position != last)
  {
    const EntityID moved = impl_->orderedLive[last];
    impl_->orderedLive[position] = moved;
    const entt::entity movedEntity = static_cast<entt::entity>(moved.entityBits_);
    impl_->registry.get<Detail::LivePosition>(movedEntity).index = position;
  }
  impl_->orderedLive.pop_back();
  impl_->registry.destroy(entity);
  return Core::Status::Ok();
}

bool EntityStore::IsAlive(EntityID id) const noexcept
{
  if (!impl_ || !id.Valid() || id.ownerToken_ != impl_->ownerToken || id.restoreEpoch_ != impl_->restoreEpoch)
    return false;
  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  return impl_->registry.valid(entity);
}

std::size_t EntityStore::AliveCount() const noexcept
{
  return impl_ ? impl_->orderedLive.size() : 0u;
}

std::span<const EntityID> EntityStore::AliveEntities() const noexcept
{
  if (!impl_)
    return {};
  return std::span<const EntityID>{impl_->orderedLive.data(), impl_->orderedLive.size()};
}

Core::Status EntityStore::SetPayload(EntityID id, EntityPayload payload)
{
  const Core::Status validation = ValidateHandle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  impl_->registry.emplace_or_replace<EntityPayload>(entity, payload);
  return Core::Status::Ok();
}

Core::Status EntityStore::GetPayload(EntityID id, EntityPayload& out) const
{
  const Core::Status validation = ValidateHandle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  if (!impl_->registry.all_of<EntityPayload>(entity))
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  out = impl_->registry.get<EntityPayload>(entity);
  return Core::Status::Ok();
}

Core::Status EntityStore::RemovePayload(EntityID id)
{
  const Core::Status validation = ValidateHandle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  if (!impl_->registry.all_of<EntityPayload>(entity))
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  static_cast<void>(impl_->registry.remove<EntityPayload>(entity));
  return Core::Status::Ok();
}

bool EntityStore::HasPayload(EntityID id) const noexcept
{
  if (!IsAlive(id))
    return false;
  const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
  return impl_->registry.all_of<EntityPayload>(entity);
}

EntityStoreSnapshot EntityStore::Capture() const
{
  EntityStoreSnapshot snapshot;
  if (!impl_)
    return snapshot;
  snapshot.records.reserve(impl_->orderedLive.size());
  for (const EntityID id : impl_->orderedLive)
  {
    EntitySnapshotRecord record;
    const entt::entity entity = static_cast<entt::entity>(id.entityBits_);
    if (impl_->registry.all_of<EntityPayload>(entity))
      record.payload = impl_->registry.get<EntityPayload>(entity);
    snapshot.records.push_back(std::move(record));
  }
  return snapshot;
}

Core::Status EntityStore::ValidateSnapshot(const EntityStoreSnapshot& snapshot) const
{
  if (snapshot.version != EntitySnapshotVersion)
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.invalid_snapshot",
                               "Entity snapshot version is not supported");
  if (snapshot.records.size() > EntityCapacity)
    return Core::Status::Error(Core::ErrorCategory::Validation, "entity.invalid_snapshot",
                               "Entity snapshot exceeds the EnTT entity capacity");
  return Core::Status::Ok();
}

Core::Status EntityStore::Restore(const EntityStoreSnapshot& snapshot)
{
  if (!impl_)
    return Core::Status::Error(Core::ErrorCategory::InternalDefect, "entity.store_unavailable",
                               "Entity store is not available");
  const Core::Status validation = ValidateSnapshot(snapshot);
  if (!validation)
    return validation;

  ++impl_->restoreEpoch;
  impl_->registry.clear();
  impl_->orderedLive.clear();
  impl_->orderedLive.reserve(snapshot.records.size());
  for (const EntitySnapshotRecord& record : snapshot.records)
  {
    const entt::entity entity = impl_->registry.create();
    const EntityID id{impl_->ownerToken, impl_->restoreEpoch, static_cast<std::uint32_t>(entt::to_integral(entity))};
    const std::size_t position = impl_->orderedLive.size();
    impl_->registry.emplace<Detail::LivePosition>(entity, Detail::LivePosition{position});
    if (record.payload.has_value())
      impl_->registry.emplace<EntityPayload>(entity, *record.payload);
    impl_->orderedLive.push_back(id);
  }
  return Core::Status::Ok();
}

} // namespace CT::Sim
