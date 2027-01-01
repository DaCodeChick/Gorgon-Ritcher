#include "entity_store_access.hpp"

#include "entity_store_internal.hpp"

namespace ct::sim::detail
{

entt::registry& EntityStoreAccess::registry(EntityStore& store) noexcept
{
  return store.impl_->registry;
}

const entt::registry& EntityStoreAccess::registry(const EntityStore& store) noexcept
{
  return store.impl_->registry;
}

core::Status EntityStoreAccess::resolve(const EntityStore& store, EntityId id,
                                        entt::entity& out) noexcept
{
  out = entt::null;
  const core::Status status = store.validate_handle(id);
  if (!status)
    return status;
  out = static_cast<entt::entity>(id.entity_bits_);
  return core::Status::ok();
}

}  // namespace ct::sim::detail
