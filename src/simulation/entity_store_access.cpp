#include "entity_store_access.hpp"

#include "entity_store_internal.hpp"

namespace CT::Sim::Detail
{

entt::registry& EntityStoreAccess::Registry(EntityStore& store) noexcept
{
  return store.impl_->registry;
}

const entt::registry& EntityStoreAccess::Registry(const EntityStore& store) noexcept
{
  return store.impl_->registry;
}

Core::Status EntityStoreAccess::Resolve(const EntityStore& store, EntityID id, entt::entity& out) noexcept
{
  out = entt::null;
  const Core::Status status = store.ValidateHandle(id);
  if (!status)
    return status;
  out = static_cast<entt::entity>(id.entityBits_);
  return Core::Status::Ok();
}

} // namespace CT::Sim::Detail
