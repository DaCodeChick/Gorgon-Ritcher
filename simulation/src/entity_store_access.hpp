#pragma once

// Internal simulation-only access boundary for native systems that need direct
// EnTT registry/views/component access without exposing EnTT in public headers.
// This header is not installed or part of the public ct::sim include surface.

#include <ct/sim/entity_store.hpp>

#include <entt/entt.hpp>

namespace ct::sim::detail
{

class EntityStoreAccess final
{
public:
  [[nodiscard]] static entt::registry& registry(EntityStore& store) noexcept;
  [[nodiscard]] static const entt::registry& registry(const EntityStore& store) noexcept;

  // Validates runtime ownership, restoration epoch and EnTT liveness before
  // returning the underlying EnTT entity. Returns entt::null on failure.
  [[nodiscard]] static core::Status resolve(const EntityStore& store, EntityId id,
                                            entt::entity& out) noexcept;
};

}  // namespace ct::sim::detail
