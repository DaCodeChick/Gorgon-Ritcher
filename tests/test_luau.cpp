#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <lua.h>
#include <luacode.h>
#include <lualib.h>

namespace
{

struct AllocProbe final
{
  std::size_t bytes{0};
  std::size_t peak{0};
  std::size_t allocations{0};
  std::size_t frees{0};
  bool failed{false};
};

void* probe_alloc(void* userdata, void* pointer, std::size_t old_size, std::size_t new_size)
{
  AllocProbe* probe = static_cast<AllocProbe*>(userdata);
  if (new_size == 0)
  {
    if (pointer != nullptr)
    {
      if (old_size <= probe->bytes)
        probe->bytes -= old_size;
      else
        probe->bytes = 0;
      std::free(pointer);
      ++probe->frees;
    }
    return nullptr;
  }
  const std::size_t previous = pointer == nullptr ? 0 : old_size;
  if (new_size > probe->bytes && previous < new_size)
    probe->peak = probe->bytes - previous + new_size > probe->peak ? probe->bytes - previous + new_size : probe->peak;
  void* result = std::realloc(pointer, new_size);
  if (result == nullptr)
  {
    probe->failed = true;
    return nullptr;
  }
  if (pointer == nullptr)
    ++probe->allocations;
  if (new_size >= previous)
    probe->bytes += new_size - previous;
  else
    probe->bytes -= previous - new_size;
  return result;
}

int probe_line(lua_State* L)
{
  for (int level = 0; level <= 3; ++level)
  {
    lua_Debug debug{};
    if (lua_getinfo(L, level, "l", &debug) != 0 && debug.currentline > 0)
    {
      lua_pushinteger(L, debug.currentline);
      return 1;
    }
  }
  lua_pushinteger(L, 0);
  return 1;
}

int probe_wait(lua_State* L)
{
  return lua_yield(L, 0);
}

int probe_nop(lua_State* L)
{
  lua_pushinteger(L, 7);
  return 1;
}

struct InterruptProbe final
{
  int calls{0};
};

InterruptProbe* g_interrupt_probe = nullptr;

void interrupt_callback(lua_State* L, int gc)
{
  if (gc >= 0 || g_interrupt_probe == nullptr)
    return;
  ++g_interrupt_probe->calls;
  if (g_interrupt_probe->calls > 200)
    luaL_error(L, "probe interrupt budget exceeded");
}

bool compile_chunk(lua_State* L, const char* source, const char* name, int optimization, int debug_level)
{
  lua_CompileOptions options{};
  options.optimizationLevel = optimization;
  options.debugLevel = debug_level;
  std::size_t bytecode_size = 0;
  char* bytecode = luau_compile(source, std::strlen(source), &options, &bytecode_size);
  if (bytecode == nullptr || bytecode_size == 0)
  {
    std::free(bytecode);
    return false;
  }
  const int status = luau_load(L, name, bytecode, bytecode_size, 0);
  std::free(bytecode);
  return status == 0;
}

bool test_smoke()
{
  constexpr const char* source = "return 40 + 2";
  std::size_t bytecode_size = 0;
  char* bytecode = luau_compile(source, std::strlen(source), nullptr, &bytecode_size);
  if (bytecode == nullptr || bytecode_size == 0)
    return false;
  lua_State* state = luaL_newstate();
  if (state == nullptr)
  {
    std::free(bytecode);
    return false;
  }
  luaL_openlibs(state);
  const int load_status = luau_load(state, "=m1_smoke", bytecode, bytecode_size, 0);
  std::free(bytecode);
  if (load_status != 0)
  {
    lua_close(state);
    return false;
  }
  const int call_status = lua_pcall(state, 0, 1, 0);
  const int result = lua_tointeger(state, -1);
  lua_close(state);
  return call_status == 0 && result == 42;
}

bool test_allocator_sandbox_and_readonly()
{
  AllocProbe probe;
  lua_State* state = lua_newstate(&probe_alloc, &probe);
  if (state == nullptr)
    return false;
  luaL_openlibs(state);
  lua_newtable(state);
  lua_setreadonly(state, -1, 1);
  if (lua_getreadonly(state, -1) != 1)
  {
    lua_close(state);
    return false;
  }
  lua_setfield(state, LUA_GLOBALSINDEX, "probe_ro");
  luaL_sandbox(state);
  const bool loaded_ro = compile_chunk(state, "probe_ro.marker = 1\n", "=probe_ro", 1, 1);
  if (!loaded_ro)
  {
    lua_close(state);
    return false;
  }
  const int ro_status = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  if (ro_status == 0)
  {
    lua_close(state);
    return false;
  }

  const bool loaded_global = compile_chunk(state, "unexpected_global = 1\n", "=probe_sandbox", 1, 1);
  if (!loaded_global)
  {
    lua_close(state);
    return false;
  }
  const int sandbox_status = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  if (sandbox_status == 0)
  {
    lua_close(state);
    return false;
  }

  lua_setsafeenv(state, LUA_GLOBALSINDEX, 1);
  lua_close(state);
  return probe.peak > 0 && probe.allocations > 0 && probe.frees > 0 && probe.bytes == 0 && !probe.failed;
}

bool test_thread_sandbox_yield_xmove_ref_and_line()
{
  AllocProbe probe;
  lua_State* state = lua_newstate(&probe_alloc, &probe);
  if (state == nullptr)
    return false;
  luaL_openlibs(state);
  luaL_sandbox(state);

  lua_newtable(state);
  lua_pushcclosure(state, probe_wait, "wait", 0);
  lua_setfield(state, -2, "wait");
  lua_pushcclosure(state, probe_line, "line", 0);
  lua_setfield(state, -2, "line");
  lua_pushcclosure(state, probe_nop, "nop", 0);
  lua_setfield(state, -2, "nop");
  const int host_table = lua_gettop(state);
  const int host_ref = lua_ref(state, host_table);
  if (host_ref < 0)
  {
    lua_close(state);
    return false;
  }

  lua_State* loader = lua_newthread(state);
  luaL_sandboxthread(loader);
  lua_setsafeenv(loader, LUA_GLOBALSINDEX, 0);
  lua_getref(state, host_ref);
  lua_xmove(state, loader, 1);
  lua_setfield(loader, LUA_GLOBALSINDEX, "host");
  lua_setsafeenv(loader, LUA_GLOBALSINDEX, 1);

  constexpr const char* source =
    "local ready = true\n"
    "local function probe_body()\n"
    "  host.wait()\n"
    "  return host.line()\n"
    "end\n"
    "return probe_body()\n";
  if (!compile_chunk(loader, source, "=probe_thread", 1, 1))
  {
    lua_close(state);
    return false;
  }
  const int first_status = lua_resume(loader, nullptr, 0);
  if (first_status != LUA_YIELD)
  {
    lua_close(state);
    return false;
  }
  const int second_status = lua_resume(loader, nullptr, 0);
  const int line = lua_tointeger(loader, -1);
  if (second_status != LUA_OK || line != 4)
  {
    lua_close(state);
    return false;
  }

  lua_pushinteger(state, 123);
  lua_xmove(state, loader, 1);
  const bool moved_ok = lua_gettop(loader) >= 2 && lua_tointeger(loader, -1) == 123;
  lua_unref(state, host_ref);
  lua_close(state);
  return moved_ok && probe.bytes == 0 && !probe.failed;
}

bool test_interrupt_abort()
{
  lua_State* state = luaL_newstate();
  if (state == nullptr)
    return false;
  luaL_openlibs(state);
  luaL_sandbox(state);
  InterruptProbe probe;
  g_interrupt_probe = &probe;
  lua_Callbacks* callbacks = lua_callbacks(state);
  callbacks->userdata = &probe;
  callbacks->interrupt = &interrupt_callback;
  constexpr const char* source = "local counter = 0\nwhile true do counter = counter + 1 end\nreturn counter\n";
  if (!compile_chunk(state, source, "=probe_loop", 1, 1))
  {
    callbacks->interrupt = nullptr;
    g_interrupt_probe = nullptr;
    lua_close(state);
    return false;
  }
  const int status = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  callbacks->interrupt = nullptr;
  g_interrupt_probe = nullptr;
  lua_close(state);
  return status != 0 && probe.calls > 200 && probe.calls <= 400;
}

} // namespace

int main()
{
  if (!test_smoke())
    return 1;
  if (!test_allocator_sandbox_and_readonly())
    return 2;
  if (!test_thread_sandbox_yield_xmove_ref_and_line())
    return 3;
  if (!test_interrupt_abort())
    return 4;
  std::cout << "m1-luau: all probes passed\n";
  return 0;
}
