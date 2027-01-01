#include <ct/sim/entity_store.hpp>

#include "entity_store_internal.hpp"

#include <entt/entt.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace ct::sim
{

static_assert(sizeof(entt::entity) == 4u, "EnTT entity representation must remain 32-bit");
static_assert(std::popcount(kEntityIndexMask) == kEntityVersionShift);
static_assert(entt::entt_traits<entt::entity>::entity_mask == kEntityIndexMask);
static_assert(entt::entt_traits<entt::entity>::version_mask == kEntityVersionMask);
static_assert(static_cast<std::uint32_t>(entt::entt_traits<entt::entity>::to_integral(
                  static_cast<entt::entity>(entt::null))) == 0xFFFFFFFFu);

EntityStore::EntityStore() : impl_(std::make_unique<detail::EntityStoreState>())
{
}

EntityStore::~EntityStore() = default;
EntityStore::EntityStore(EntityStore&&) noexcept = default;
EntityStore& EntityStore::operator=(EntityStore&&) noexcept = default;

core::Status EntityStore::validate_handle(EntityId id) const noexcept
{
  if (!impl_)
    return core::Status::error(core::ErrorCategory::internal_defect, "entity.store_unavailable",
                               "Entity store is not available");
  if (!id.valid())
    return core::Status::error(core::ErrorCategory::validation, "entity.invalid_handle",
                               "Entity handle is invalid");
  if (id.owner_token_ != impl_->owner_token)
    return core::Status::error(core::ErrorCategory::validation, "entity.foreign_handle",
                               "Entity handle belongs to a different entity store");
  if (id.restore_epoch_ != impl_->restore_epoch)
    return core::Status::error(core::ErrorCategory::validation, "entity.stale_handle",
                               "Entity handle was invalidated by snapshot restoration");
  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  if (!impl_->registry.valid(entity))
    return core::Status::error(core::ErrorCategory::validation, "entity.stale_handle",
                               "Entity handle is stale or no longer alive");
  return core::Status::ok();
}

core::Status EntityStore::create(EntityId& out)
{
  if (!impl_)
    return core::Status::error(core::ErrorCategory::internal_defect, "entity.store_unavailable",
                               "Entity store is not available");
  if (impl_->ordered_live.size() >= kEntityCapacity)
    return core::Status::error(core::ErrorCategory::resource_exhausted,
                               "entity.capacity_exhausted",
                               "EnTT entity index capacity is exhausted");

  const entt::entity entity = impl_->registry.create();
  const EntityId id{impl_->owner_token, impl_->restore_epoch,
                    static_cast<std::uint32_t>(entt::to_integral(entity))};
  const std::size_t position = impl_->ordered_live.size();
  impl_->registry.emplace<detail::LivePosition>(entity, detail::LivePosition{position});
  impl_->ordered_live.push_back(id);
  out = id;
  return core::Status::ok();
}

core::Status EntityStore::destroy(EntityId id)
{
  const core::Status validation = validate_handle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  const std::size_t position = impl_->registry.get<detail::LivePosition>(entity).index;
  if (position >= impl_->ordered_live.size() || !(impl_->ordered_live[position] == id))
    return core::Status::error(core::ErrorCategory::internal_defect,
                               "entity.internal_inconsistency",
                               "Entity live-order invariant is inconsistent");

  const std::size_t last = impl_->ordered_live.size() - 1u;
  if (position != last)
  {
    const EntityId moved = impl_->ordered_live[last];
    impl_->ordered_live[position] = moved;
    const entt::entity moved_entity = static_cast<entt::entity>(moved.entity_bits_);
    impl_->registry.get<detail::LivePosition>(moved_entity).index = position;
  }
  impl_->ordered_live.pop_back();
  impl_->registry.destroy(entity);
  return core::Status::ok();
}

bool EntityStore::is_alive(EntityId id) const noexcept
{
  if (!impl_ || !id.valid() || id.owner_token_ != impl_->owner_token ||
      id.restore_epoch_ != impl_->restore_epoch)
    return false;
  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  return impl_->registry.valid(entity);
}

std::size_t EntityStore::alive_count() const noexcept
{
  return impl_ ? impl_->ordered_live.size() : 0u;
}

std::span<const EntityId> EntityStore::alive_entities() const noexcept
{
  if (!impl_)
    return {};
  return std::span<const EntityId>{impl_->ordered_live.data(), impl_->ordered_live.size()};
}

core::Status EntityStore::set_payload(EntityId id, EntityPayload payload)
{
  const core::Status validation = validate_handle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  impl_->registry.emplace_or_replace<EntityPayload>(entity, payload);
  return core::Status::ok();
}

core::Status EntityStore::get_payload(EntityId id, EntityPayload& out) const
{
  const core::Status validation = validate_handle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  if (!impl_->registry.all_of<EntityPayload>(entity))
    return core::Status::error(core::ErrorCategory::validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  out = impl_->registry.get<EntityPayload>(entity);
  return core::Status::ok();
}

core::Status EntityStore::remove_payload(EntityId id)
{
  const core::Status validation = validate_handle(id);
  if (!validation)
    return validation;

  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  if (!impl_->registry.all_of<EntityPayload>(entity))
    return core::Status::error(core::ErrorCategory::validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  static_cast<void>(impl_->registry.remove<EntityPayload>(entity));
  return core::Status::ok();
}

bool EntityStore::has_payload(EntityId id) const noexcept
{
  if (!is_alive(id))
    return false;
  const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
  return impl_->registry.all_of<EntityPayload>(entity);
}

EntityStoreSnapshot EntityStore::capture() const
{
  EntityStoreSnapshot snapshot;
  if (!impl_)
    return snapshot;
  snapshot.records.reserve(impl_->ordered_live.size());
  for (const EntityId id : impl_->ordered_live)
  {
    EntitySnapshotRecord record;
    const entt::entity entity = static_cast<entt::entity>(id.entity_bits_);
    if (impl_->registry.all_of<EntityPayload>(entity))
      record.payload = impl_->registry.get<EntityPayload>(entity);
    snapshot.records.push_back(std::move(record));
  }
  return snapshot;
}

core::Status EntityStore::validate_snapshot(const EntityStoreSnapshot& snapshot) const
{
  if (snapshot.version != kEntitySnapshotVersion)
    return core::Status::error(core::ErrorCategory::validation, "entity.invalid_snapshot",
                               "Entity snapshot version is not supported");
  if (snapshot.records.size() > kEntityCapacity)
    return core::Status::error(core::ErrorCategory::validation, "entity.invalid_snapshot",
                               "Entity snapshot exceeds the EnTT entity capacity");
  return core::Status::ok();
}

core::Status EntityStore::restore(const EntityStoreSnapshot& snapshot)
{
  if (!impl_)
    return core::Status::error(core::ErrorCategory::internal_defect, "entity.store_unavailable",
                               "Entity store is not available");
  const core::Status validation = validate_snapshot(snapshot);
  if (!validation)
    return validation;

  ++impl_->restore_epoch;
  impl_->registry.clear();
  impl_->ordered_live.clear();
  impl_->ordered_live.reserve(snapshot.records.size());
  for (const EntitySnapshotRecord& record : snapshot.records)
  {
    const entt::entity entity = impl_->registry.create();
    const EntityId id{impl_->owner_token, impl_->restore_epoch,
                      static_cast<std::uint32_t>(entt::to_integral(entity))};
    const std::size_t position = impl_->ordered_live.size();
    impl_->registry.emplace<detail::LivePosition>(entity, detail::LivePosition{position});
    if (record.payload.has_value())
      impl_->registry.emplace<EntityPayload>(entity, *record.payload);
    impl_->ordered_live.push_back(id);
  }
  return core::Status::ok();
}

}  // namespace ct::sim
