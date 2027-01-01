#include <gorgon/sim/entity_store.hpp>

#include <limits>
#include <utility>

#include <entt/entt.hpp>

namespace ct::sim
{

struct EntityStore::Impl final
{
  struct Slot final
  {
    std::uint32_t generation{0};
    bool alive{false};
    bool exhausted{false};
    entt::entity entity{entt::null};
  };

  explicit Impl(EntityStoreOptions input_options) : options(input_options)
  {
    if (options.max_generation == 0)
      options.max_generation = 1;
  }

  [[nodiscard]] core::Status validate_alive(EntityId id) const
  {
    if (id.generation == 0 || static_cast<std::size_t>(id.index) >= slots.size())
      return core::Status::error(core::ErrorCategory::validation, "entity.invalid_handle",
                                 "Entity handle is invalid");
    const Slot& slot = slots[static_cast<std::size_t>(id.index)];
    if (!slot.alive || slot.generation != id.generation)
      return core::Status::error(core::ErrorCategory::validation, "entity.stale_handle",
                                 "Entity handle is stale or no longer alive");
    return core::Status::ok();
  }

  [[nodiscard]] core::Status validate_snapshot_shape(const EntityStoreSnapshot& snapshot) const
  {
    if (!(snapshot.options == options))
      return core::Status::error(core::ErrorCategory::validation, "entity.options_mismatch",
                                 "Entity snapshot generation options do not match this store");

    for (const EntitySlotSnapshot& slot : snapshot.slots)
    {
      if (slot.generation > options.max_generation)
        return core::Status::error(core::ErrorCategory::validation, "entity.invalid_snapshot",
                                   "Entity snapshot generation exceeds its limit");
      if (slot.alive)
      {
        if (slot.generation == 0 || slot.exhausted)
          return core::Status::error(core::ErrorCategory::validation, "entity.invalid_snapshot",
                                     "Live entity snapshot slot has an invalid state");
      }
      else
      {
        if (slot.payload.has_value() || (slot.exhausted && slot.generation != options.max_generation) ||
            (!slot.exhausted && slot.generation == options.max_generation))
          return core::Status::error(core::ErrorCategory::validation, "entity.invalid_snapshot",
                                     "Dead entity snapshot slot has an invalid state");
      }
    }
    return core::Status::ok();
  }

  EntityStoreOptions options{};
  entt::registry registry{};
  std::vector<Slot> slots{};
};

EntityStore::EntityStore(EntityStoreOptions options) : impl_(std::make_unique<Impl>(options))
{
}

EntityStore::~EntityStore() = default;
EntityStore::EntityStore(EntityStore&&) noexcept = default;
EntityStore& EntityStore::operator=(EntityStore&&) noexcept = default;

core::Status EntityStore::create(EntityId& out)
{
  std::size_t index = 0;
  for (; index < impl_->slots.size(); ++index)
  {
    const Impl::Slot& slot = impl_->slots[index];
    if (!slot.alive && !slot.exhausted && slot.generation < impl_->options.max_generation)
      break;
  }

  if (index == impl_->slots.size())
  {
    if (impl_->slots.size() >=
        static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()))
      return core::Status::error(core::ErrorCategory::resource_exhausted, "entity.capacity_exhausted",
                                 "Entity slot index space is exhausted");
    impl_->slots.emplace_back();
  }

  Impl::Slot& slot = impl_->slots[index];
  const entt::entity entity = impl_->registry.create();
  slot.entity = entity;
  slot.generation += 1;
  slot.alive = true;
  slot.exhausted = false;
  out = EntityId{static_cast<std::uint32_t>(index), slot.generation};
  return core::Status::ok();
}

core::Status EntityStore::destroy(EntityId id)
{
  const core::Status validation = impl_->validate_alive(id);
  if (!validation)
    return validation;

  Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  impl_->registry.destroy(slot.entity);
  slot.entity = entt::null;
  slot.alive = false;
  if (slot.generation >= impl_->options.max_generation)
    slot.exhausted = true;
  return core::Status::ok();
}

bool EntityStore::is_alive(EntityId id) const noexcept
{
  if (id.generation == 0 || static_cast<std::size_t>(id.index) >= impl_->slots.size())
    return false;
  const Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  return slot.alive && slot.generation == id.generation;
}

std::size_t EntityStore::alive_count() const noexcept
{
  std::size_t count = 0;
  for (const Impl::Slot& slot : impl_->slots)
  {
    if (slot.alive)
      ++count;
  }
  return count;
}

std::vector<EntityId> EntityStore::alive_entities() const
{
  std::vector<EntityId> result;
  result.reserve(alive_count());
  for (std::size_t index = 0; index < impl_->slots.size(); ++index)
  {
    const Impl::Slot& slot = impl_->slots[index];
    if (slot.alive)
      result.push_back(EntityId{static_cast<std::uint32_t>(index), slot.generation});
  }
  return result;
}

core::Status EntityStore::set_payload(EntityId id, EntityPayload payload)
{
  const core::Status validation = impl_->validate_alive(id);
  if (!validation)
    return validation;

  Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  impl_->registry.emplace_or_replace<EntityPayload>(slot.entity, payload);
  return core::Status::ok();
}

core::Status EntityStore::get_payload(EntityId id, EntityPayload& out) const
{
  const core::Status validation = impl_->validate_alive(id);
  if (!validation)
    return validation;

  const Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  if (!impl_->registry.all_of<EntityPayload>(slot.entity))
    return core::Status::error(core::ErrorCategory::validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  out = impl_->registry.get<EntityPayload>(slot.entity);
  return core::Status::ok();
}

core::Status EntityStore::remove_payload(EntityId id)
{
  const core::Status validation = impl_->validate_alive(id);
  if (!validation)
    return validation;

  const Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  if (!impl_->registry.all_of<EntityPayload>(slot.entity))
    return core::Status::error(core::ErrorCategory::validation, "entity.missing_payload",
                               "Entity has no synthetic payload component");
  static_cast<void>(impl_->registry.remove<EntityPayload>(slot.entity));
  return core::Status::ok();
}

bool EntityStore::has_payload(EntityId id) const noexcept
{
  if (!is_alive(id))
    return false;
  const Impl::Slot& slot = impl_->slots[static_cast<std::size_t>(id.index)];
  return impl_->registry.all_of<EntityPayload>(slot.entity);
}

EntityStoreSnapshot EntityStore::capture() const
{
  EntityStoreSnapshot snapshot;
  snapshot.options = impl_->options;
  snapshot.slots.reserve(impl_->slots.size());
  for (const Impl::Slot& slot : impl_->slots)
  {
    EntitySlotSnapshot entry;
    entry.generation = slot.generation;
    entry.alive = slot.alive;
    entry.exhausted = slot.exhausted;
    if (slot.alive && impl_->registry.all_of<EntityPayload>(slot.entity))
      entry.payload = impl_->registry.get<EntityPayload>(slot.entity);
    snapshot.slots.push_back(std::move(entry));
  }
  return snapshot;
}

core::Status EntityStore::validate_snapshot(const EntityStoreSnapshot& snapshot) const
{
  return impl_->validate_snapshot_shape(snapshot);
}

core::Status EntityStore::restore(const EntityStoreSnapshot& snapshot)
{
  const core::Status validation = impl_->validate_snapshot_shape(snapshot);
  if (!validation)
    return validation;

  impl_->registry.clear();
  impl_->slots.clear();
  impl_->slots.reserve(snapshot.slots.size());
  for (const EntitySlotSnapshot& entry : snapshot.slots)
  {
    Impl::Slot slot;
    slot.generation = entry.generation;
    slot.alive = entry.alive;
    slot.exhausted = entry.exhausted;
    if (entry.alive)
    {
      const entt::entity entity = impl_->registry.create();
      slot.entity = entity;
      if (entry.payload.has_value())
        impl_->registry.emplace<EntityPayload>(entity, *entry.payload);
    }
    impl_->slots.push_back(slot);
  }
  return core::Status::ok();
}

EntityStoreOptions EntityStore::options() const noexcept
{
  return impl_->options;
}

}  // namespace ct::sim
