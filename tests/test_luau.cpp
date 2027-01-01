#include <luacode.h>
#include <lua.h>
#include <lualib.h>

#include <cstdlib>
#include <cstring>

int main()
{
  constexpr const char* source = "return 40 + 2";
  size_t bytecode_size = 0;
  char* bytecode = luau_compile(source, std::strlen(source), nullptr, &bytecode_size);
  if (bytecode == nullptr || bytecode_size == 0)
  {
    std::free(bytecode);
    return 1;
  }

  lua_State* state = luaL_newstate();
  if (state == nullptr)
  {
    std::free(bytecode);
    return 2;
  }

  luaL_openlibs(state);
  const int load_status = luau_load(state, "=m1_smoke", bytecode, bytecode_size, 0);
  std::free(bytecode);
  if (load_status != 0)
  {
    lua_close(state);
    return 3;
  }

  const int call_status = lua_pcall(state, 0, 1, 0);
  if (call_status != 0)
  {
    lua_close(state);
    return 4;
  }

  const int result = lua_tointeger(state, -1);
  lua_close(state);
  return result == 42 ? 0 : 5;
}
