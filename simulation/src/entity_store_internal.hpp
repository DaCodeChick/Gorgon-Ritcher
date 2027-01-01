#pragma once

#include <ct/sim/entity_store.hpp>

#include <entt/entt.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ct::sim::detail
{

// EnTT component recording an entity's position in the explicit deterministic
// live-order vector. This keeps create/destroy/count/enumeration O(1) without a
// parallel slot table or linear scans.
struct LivePosition final
{
  std::size_t index{0};
};

inline std::atomic<std::uint64_t> next_entity_store_token{1};

struct EntityStoreState final
{
  std::uint64_t owner_token{0};
  std::uint64_t restore_epoch{1};
  entt::registry registry{};
  std::vector<EntityId> ordered_live{};

  EntityStoreState() noexcept : owner_token(allocate_owner_token()) {}

  static std::uint64_t allocate_owner_token() noexcept
  {
    std::uint64_t token = next_entity_store_token.fetch_add(1, std::memory_order_relaxed);
    if (token == 0)
      token = next_entity_store_token.fetch_add(1, std::memory_order_relaxed);
    return token;
  }
};

}  // namespace ct::sim::detail
