#pragma once

#include <ct/sim/entity_store.hpp>

#include <entt/entt.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

/// @brief Internal simulation implementation details not part of the public API.
namespace ct::sim::detail
{

/// @brief EnTT component recording an entity's position in the explicit deterministic
/// live-order vector.
///
/// This keeps create/destroy/count/enumeration O(1) without a parallel slot table or
/// linear scans. The index is kept consistent with `EntityStoreState::ordered_live` by
/// `EntityStore` and is an internal implementation invariant.
struct LivePosition final
{
  /// Index into `EntityStoreState::ordered_live` of the owning entity handle.
  std::size_t index{0};
};

/// @brief Process-wide atomic counter used to allocate nonzero runtime owner tokens.
///
/// Owner tokens distinguish handles issued by different store instances; zero is
/// reserved for invalid handles and is skipped by `EntityStoreState::allocate_owner_token`.
inline std::atomic<std::uint64_t> next_entity_store_token{1};

/// @brief Heap-owned EnTT registry and deterministic live-order state of one store.
///
/// Internal output type of `std::make_unique` used by `EntityStore`, which keeps EnTT
/// private from public headers. Invariant: `ordered_live` contains each live entity
/// exactly once in deterministic order and `LivePosition` matches each handle's index.
struct EntityStoreState final
{
  /// Nonzero runtime owner token shared by every handle issued by this store.
  std::uint64_t owner_token{0};
  /// Monotonic restoration epoch; starts at 1 and increments on each successful restore.
  std::uint64_t restore_epoch{1};
  /// EnTT registry owning entity allocation, validity, versions and component storage.
  entt::registry registry{};
  /// Live handles in deterministic enumeration order.
  std::vector<EntityId> ordered_live{};

  /// @brief Allocates a fresh nonzero runtime owner token for this store.
  EntityStoreState() noexcept : owner_token(allocate_owner_token()) {}

  /// @brief Fetches the next nonzero runtime owner token atomically.
  /// @return Nonzero token unique within the process until 64-bit wrap-around.
  static std::uint64_t allocate_owner_token() noexcept
  {
    std::uint64_t token = next_entity_store_token.fetch_add(1, std::memory_order_relaxed);
    if (token == 0)
      token = next_entity_store_token.fetch_add(1, std::memory_order_relaxed);
    return token;
  }
};

}  // namespace ct::sim::detail
