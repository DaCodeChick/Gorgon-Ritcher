# Dependency compatibility policy for Gorgon Ritcher (R6-DEC-001 D1.4 correction).
#
# Reference pins in Dependencies.lock.cmake are reproducibility and fallback references,
# not automatic compatibility bounds. Compatibility is established from required APIs,
# targets, representation guarantees and compile/link/execution verification:
#
# - SDL3: major series 3 at >= 3.2.0 (first stable SDL3 release; the engine uses only
#   core lifecycle APIs present there: SDL_Init, SDL_Quit, SDL_GetError and version
#   macros). Compatible 3.x minor/patch releases are accepted when the compile/link
#   capability probe succeeds. SDL2 and SDL4 are rejected. Only SDL3 3.4.22 has been
#   compiled and executed in this repository; other 3.x releases are accepted under
#   SDL3's documented backward-compatible API/ABI policy subject to the capability probe.
# - EnTT: major series 4 at >= 4.0.0. The engine requires the 32-bit default entity
#   representation (20-bit index mask 0xFFFFF, 12-bit version mask 0xFFF, 0xFFFFFFFF null
#   sentinel), registry/entity/component operations, views and versioned entity traits.
#   Compatible 4.x minor/patch releases are accepted when the representation static
#   assertions and API probe succeed. Earlier majors and EnTT 5.x are rejected because
#   their representation/API compatibility is not established. Only EnTT 4.0.0 has been
#   compiled and executed in this repository; other 4.x releases are accepted under the
#   same verified API/representation contract.
# - Luau: pre-1.0 dependency with independent release numbering; no conventional
#   major/minor/patch compatibility range or exact 0.751 gate is applied. Compatibility
#   requires the supported compiler/VM target pair and successful compile/link checks of
#   the required compiler/VM APIs (luau_compile, luaL_newstate, luaL_openlibs, luau_load,
#   lua_pcall, lua_tointeger, lua_close). Version metadata is reported when the package
#   supplies it and is not required. Only Luau 0.751 has been compiled and executed in
#   this repository; compatibility with any other Luau release is unverified until it is
#   actually tested. A CLI-only Luau installation remains insufficient.
#
# Exact pinned versions remain mandatory only in CT_DEPENDENCY_MODE=PINNED. Installed
# artifacts are never claimed to be SHA256-verified.

include_guard(GLOBAL)

set(CT_SDL3_COMPAT_MIN_VERSION "3.2.0")
set(CT_SDL3_COMPAT_MAX_EXCLUSIVE_VERSION "4.0.0")
set(CT_ENTT_COMPAT_MIN_VERSION "4.0.0")
set(CT_ENTT_COMPAT_MAX_EXCLUSIVE_VERSION "5.0.0")

function(ct_dependency_sdl3_version_compatible version out_ok out_reason)
  set(ok FALSE)
  set(reason "")
  if(version STREQUAL "")
    set(reason "SDL3 package does not report a version")
  elseif(version VERSION_LESS "${CT_SDL3_COMPAT_MIN_VERSION}"
         OR NOT version VERSION_LESS "${CT_SDL3_COMPAT_MAX_EXCLUSIVE_VERSION}")
    set(reason
      "SDL3 ${version} is outside the supported compatibility range (>= ${CT_SDL3_COMPAT_MIN_VERSION}, < ${CT_SDL3_COMPAT_MAX_EXCLUSIVE_VERSION})")
  else()
    set(ok TRUE)
  endif()
  set(${out_ok} "${ok}" PARENT_SCOPE)
  set(${out_reason} "${reason}" PARENT_SCOPE)
endfunction()

function(ct_dependency_entt_version_compatible version out_ok out_reason)
  set(ok FALSE)
  set(reason "")
  if(version STREQUAL "")
    set(reason "EnTT package does not report a version")
  elseif(version VERSION_LESS "${CT_ENTT_COMPAT_MIN_VERSION}"
         OR NOT version VERSION_LESS "${CT_ENTT_COMPAT_MAX_EXCLUSIVE_VERSION}")
    set(reason
      "EnTT ${version} is outside the supported compatibility range (>= ${CT_ENTT_COMPAT_MIN_VERSION}, < ${CT_ENTT_COMPAT_MAX_EXCLUSIVE_VERSION})")
  else()
    set(ok TRUE)
  endif()
  set(${out_ok} "${ok}" PARENT_SCOPE)
  set(${out_reason} "${reason}" PARENT_SCOPE)
endfunction()

set(CT_SDL3_API_CHECK_SOURCE
[=[
#include <SDL3/SDL.h>
#if SDL_MAJOR_VERSION != 3 || !SDL_VERSION_ATLEAST(3, 2, 0)
#error "SDL3 headers are outside the supported compatibility range (>= 3.2.0, < 4.0.0)"
#endif
int main() {
  const char* error = SDL_GetError();
  (void)error;
  if (!SDL_Init(0)) return 1;
  SDL_Quit();
  return 0;
}
]=])

set(CT_ENTT_API_CHECK_SOURCE
[=[
#include <entt/config/version.h>
#include <entt/entt.hpp>
#include <cstdint>
#if ENTT_VERSION_MAJOR != 4
#error "EnTT headers are outside the supported compatibility range (>= 4.0.0, < 5.0.0)"
#endif
static_assert(sizeof(entt::entity) == 4u, "EnTT entity representation must remain 32-bit");
static_assert(entt::entt_traits<entt::entity>::entity_mask == 0xFFFFFu,
              "EnTT usable entity index mask changed");
static_assert(entt::entt_traits<entt::entity>::version_mask == 0xFFFu,
              "EnTT entity version mask changed");
static_assert(static_cast<std::uint32_t>(entt::entt_traits<entt::entity>::to_integral(
                  static_cast<entt::entity>(entt::null))) == 0xFFFFFFFFu,
              "EnTT null entity representation changed");
int main() {
  entt::registry registry;
  auto entity = registry.create();
  registry.emplace<int>(entity, 42);
  if (!registry.valid(entity) || registry.get<int>(entity) != 42) return 1;
  auto view = registry.view<int>();
  (void)view;
  registry.destroy(entity);
  return registry.valid(entity) ? 1 : 0;
}
]=])

set(CT_LUAU_API_CHECK_SOURCE
[=[
#include <cstdlib>
#include <cstddef>
#include <lua.h>
#include <luacode.h>
#include <lualib.h>
int main() {
  const char* source = "return 1";
  size_t bytecode_size = 0;
  char* bytecode = luau_compile(source, 8, nullptr, &bytecode_size);
  if (!bytecode) return 2;
  lua_State* state = luaL_newstate();
  if (!state) {
    std::free(bytecode);
    return 3;
  }
  luaL_openlibs(state);
  int load_status = luau_load(state, "=probe", bytecode, bytecode_size, 0);
  std::free(bytecode);
  if (load_status != 0) {
    lua_close(state);
    return 4;
  }
  int call_status = lua_pcall(state, 0, 1, 0);
  int result = lua_tointeger(state, -1);
  lua_close(state);
  return (call_status == 0 && result == 1) ? 0 : 5;
}
]=])
