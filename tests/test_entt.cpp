#include <entt/entt.hpp>

int main()
{
  entt::registry registry;
  const entt::entity entity = registry.create();
  if (!registry.valid(entity))
    return 1;

  registry.emplace<int>(entity, 42);
  int& value = registry.get<int>(entity);
  if (value != 42)
    return 2;

  value = 43;
  if (registry.get<int>(entity) != 43)
    return 3;

  registry.destroy(entity);
  if (registry.valid(entity))
    return 4;

  return 0;
}
