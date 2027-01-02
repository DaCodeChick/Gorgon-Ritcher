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

void* ProbeAlloc(void* userdata, void* pointer, std::size_t oldSize, std::size_t newSize)
{
  AllocProbe* probe = static_cast<AllocProbe*>(userdata);
  if (newSize == 0)
  {
    if (pointer != nullptr)
    {
      if (oldSize <= probe->bytes)
        probe->bytes -= oldSize;
      else
        probe->bytes = 0;
      std::free(pointer);
      ++probe->frees;
    }
    return nullptr;
  }
  const std::size_t previous = pointer == nullptr ? 0 : oldSize;
  if (newSize > probe->bytes && previous < newSize)
    probe->peak = probe->bytes - previous + newSize > probe->peak ? probe->bytes - previous + newSize : probe->peak;
  void* result = std::realloc(pointer, newSize);
  if (result == nullptr)
  {
    probe->failed = true;
    return nullptr;
  }
  if (pointer == nullptr)
    ++probe->allocations;
  if (newSize >= previous)
    probe->bytes += newSize - previous;
  else
    probe->bytes -= previous - newSize;
  return result;
}

int ProbeLine(lua_State* l)
{
  for (int level = 0; level <= 3; ++level)
  {
    lua_Debug debug{};
    if (lua_getinfo(l, level, "l", &debug) != 0 && debug.currentline > 0)
    {
      lua_pushinteger(l, debug.currentline);
      return 1;
    }
  }
  lua_pushinteger(l, 0);
  return 1;
}

int ProbeWait(lua_State* l)
{
  return lua_yield(l, 0);
}

int ProbeNop(lua_State* l)
{
  lua_pushinteger(l, 7);
  return 1;
}

struct InterruptProbe final
{
  int calls{0};
};

InterruptProbe* gInterruptProbe = nullptr;

void InterruptCallback(lua_State* l, int gc)
{
  if (gc >= 0 || gInterruptProbe == nullptr)
    return;
  ++gInterruptProbe->calls;
  if (gInterruptProbe->calls > 200)
    luaL_error(l, "probe interrupt budget exceeded");
}

bool CompileChunk(lua_State* l, const char* source, const char* name, int optimization, int debugLevel)
{
  lua_CompileOptions options{};
  options.optimizationLevel = optimization;
  options.debugLevel = debugLevel;
  std::size_t bytecodeSize = 0;
  char* bytecode = luau_compile(source, std::strlen(source), &options, &bytecodeSize);
  if (bytecode == nullptr || bytecodeSize == 0)
  {
    std::free(bytecode);
    return false;
  }
  const int status = luau_load(l, name, bytecode, bytecodeSize, 0);
  std::free(bytecode);
  return status == 0;
}

bool TestSmoke()
{
  constexpr const char* Source = "return 40 + 2";
  std::size_t bytecodeSize = 0;
  char* bytecode = luau_compile(Source, std::strlen(Source), nullptr, &bytecodeSize);
  if (bytecode == nullptr || bytecodeSize == 0)
    return false;
  lua_State* state = luaL_newstate();
  if (state == nullptr)
  {
    std::free(bytecode);
    return false;
  }
  luaL_openlibs(state);
  const int loadStatus = luau_load(state, "=m1_smoke", bytecode, bytecodeSize, 0);
  std::free(bytecode);
  if (loadStatus != 0)
  {
    lua_close(state);
    return false;
  }
  const int callStatus = lua_pcall(state, 0, 1, 0);
  const int result = lua_tointeger(state, -1);
  lua_close(state);
  return callStatus == 0 && result == 42;
}

bool TestAllocatorSandboxAndReadonly()
{
  AllocProbe probe;
  lua_State* state = lua_newstate(&ProbeAlloc, &probe);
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
  const bool loadedRo = CompileChunk(state, "probe_ro.marker = 1\n", "=probe_ro", 1, 1);
  if (!loadedRo)
  {
    lua_close(state);
    return false;
  }
  const int roStatus = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  if (roStatus == 0)
  {
    lua_close(state);
    return false;
  }

  const bool loadedGlobal = CompileChunk(state, "unexpected_global = 1\n", "=probe_sandbox", 1, 1);
  if (!loadedGlobal)
  {
    lua_close(state);
    return false;
  }
  const int sandboxStatus = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  if (sandboxStatus == 0)
  {
    lua_close(state);
    return false;
  }

  lua_setsafeenv(state, LUA_GLOBALSINDEX, 1);
  lua_close(state);
  return probe.peak > 0 && probe.allocations > 0 && probe.frees > 0 && probe.bytes == 0 && !probe.failed;
}

bool TestThreadSandboxYieldXmoveRefAndLine()
{
  AllocProbe probe;
  lua_State* state = lua_newstate(&ProbeAlloc, &probe);
  if (state == nullptr)
    return false;
  luaL_openlibs(state);
  luaL_sandbox(state);

  lua_newtable(state);
  lua_pushcclosure(state, ProbeWait, "wait", 0);
  lua_setfield(state, -2, "wait");
  lua_pushcclosure(state, ProbeLine, "line", 0);
  lua_setfield(state, -2, "line");
  lua_pushcclosure(state, ProbeNop, "nop", 0);
  lua_setfield(state, -2, "nop");
  const int hostTable = lua_gettop(state);
  const int hostRef = lua_ref(state, hostTable);
  if (hostRef < 0)
  {
    lua_close(state);
    return false;
  }

  lua_State* loader = lua_newthread(state);
  luaL_sandboxthread(loader);
  lua_setsafeenv(loader, LUA_GLOBALSINDEX, 0);
  lua_getref(state, hostRef);
  lua_xmove(state, loader, 1);
  lua_setfield(loader, LUA_GLOBALSINDEX, "host");
  lua_setsafeenv(loader, LUA_GLOBALSINDEX, 1);

  constexpr const char* Source =
    "local ready = true\n"
    "local function probe_body()\n"
    "  host.wait()\n"
    "  return host.line()\n"
    "end\n"
    "return probe_body()\n";
  if (!CompileChunk(loader, Source, "=probe_thread", 1, 1))
  {
    lua_close(state);
    return false;
  }
  const int firstStatus = lua_resume(loader, nullptr, 0);
  if (firstStatus != LUA_YIELD)
  {
    lua_close(state);
    return false;
  }
  const int secondStatus = lua_resume(loader, nullptr, 0);
  const int line = lua_tointeger(loader, -1);
  if (secondStatus != LUA_OK || line != 4)
  {
    lua_close(state);
    return false;
  }

  lua_pushinteger(state, 123);
  lua_xmove(state, loader, 1);
  const bool movedOk = lua_gettop(loader) >= 2 && lua_tointeger(loader, -1) == 123;
  lua_unref(state, hostRef);
  lua_close(state);
  return movedOk && probe.bytes == 0 && !probe.failed;
}

bool TestInterruptAbort()
{
  lua_State* state = luaL_newstate();
  if (state == nullptr)
    return false;
  luaL_openlibs(state);
  luaL_sandbox(state);
  InterruptProbe probe;
  gInterruptProbe = &probe;
  lua_Callbacks* callbacks = lua_callbacks(state);
  callbacks->userdata = &probe;
  callbacks->interrupt = &InterruptCallback;
  constexpr const char* Source = "local counter = 0\nwhile true do counter = counter + 1 end\nreturn counter\n";
  if (!CompileChunk(state, Source, "=probe_loop", 1, 1))
  {
    callbacks->interrupt = nullptr;
    gInterruptProbe = nullptr;
    lua_close(state);
    return false;
  }
  const int status = lua_pcall(state, 0, 0, 0);
  lua_pop(state, 1);
  callbacks->interrupt = nullptr;
  gInterruptProbe = nullptr;
  lua_close(state);
  return status != 0 && probe.calls > 200 && probe.calls <= 400;
}

} // namespace

int main()
{
  if (!TestSmoke())
    return 1;
  if (!TestAllocatorSandboxAndReadonly())
    return 2;
  if (!TestThreadSandboxYieldXmoveRefAndLine())
    return 3;
  if (!TestInterruptAbort())
    return 4;
  std::cout << "m1-luau: all probes passed\n";
  return 0;
}
