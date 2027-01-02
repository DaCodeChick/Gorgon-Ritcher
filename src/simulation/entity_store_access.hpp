#pragma once

// Internal simulation-only access boundary for native systems that need direct
// EnTT registry/views/component access without exposing EnTT in public headers.
// This header is not installed or part of the public CT::sim include surface.

#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>

#include <entt/entt.hpp>

/// @brief Internal simulation implementation details not part of the public API.
namespace CT::Sim::Detail
{

/// @brief Friend-mediated internal access to an `EntityStore`'s EnTT registry.
///
/// This internal boundary is for verified native simulation systems that need EnTT
/// views/storage without leaking EnTT into public headers. It is not part of the public
/// API, is not stable, and callers must preserve the store's deterministic live-order and
/// ownership invariants. Not thread-safe.
class EntityStoreAccess final
{
public:
  /// @brief Returns the mutable EnTT registry of a live store.
  /// @param store Store whose registry is accessed; must outlive the returned reference
  /// and must not be a moved-from store.
  /// @return Mutable reference to the store-owned registry.
  /// @warning Direct registry mutation bypasses `EntityStore` live-order, owner-token and
  /// snapshot invariants unless the caller maintains them exactly.
  [[nodiscard]] static entt::registry& Registry(EntityStore& store) noexcept;
  /// @brief Returns the read-only EnTT registry of a live store.
  /// @param store Store whose registry is accessed; must outlive the returned reference.
  /// @return Const reference to the store-owned registry.
  [[nodiscard]] static const entt::registry& Registry(const EntityStore& store) noexcept;

  /// @brief Validates runtime ownership, restoration epoch and EnTT liveness before
  /// returning the underlying EnTT entity.
  /// @param store Store that must own the handle.
  /// @param id Candidate runtime handle.
  /// @param out Receives the underlying entity on success, or `entt::null` on failure.
  /// @return Status::Ok(); validation errors `entity.invalid_handle`, `entity.foreign_handle`
  /// or `entity.stale_handle`; internal_defect/`entity.store_unavailable`.
  [[nodiscard]] static Core::Status Resolve(const EntityStore& store, EntityID id, entt::entity& out) noexcept;
};

/// @brief Friend-mediated internal access to a `Simulation`'s mutable entity store.
///
/// This internal boundary is for trusted native systems that initialize, restore, or
/// retire field-owned entities outside an ordinary system callback. Callers must
/// preserve the simulation lifecycle, entity-store live-order, ownership, and snapshot
/// invariants.
class SimulationAccess final
{
public:
  /// @brief Returns the mutable entity store owned by a simulation.
  /// @param simulation Simulation whose store is accessed; must outlive the reference.
  /// @return Mutable reference to the simulation-owned entity store.
  [[nodiscard]] static EntityStore& Entities(Simulation& simulation) noexcept { return simulation.entities_; }
};

} // namespace CT::Sim::Detail
