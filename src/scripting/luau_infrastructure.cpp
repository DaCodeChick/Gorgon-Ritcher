#include "luau_infrastructure.hpp"

#include <ct/core/ascii.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <lua.h>
#include <luacode.h>
#include <lualib.h>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Scripting::Detail
{

void* LuauTrackedAlloc(void* userdata, void* pointer, std::size_t oldSize, std::size_t newSize) noexcept
{
  LuauAllocState* state = static_cast<LuauAllocState*>(userdata);
  if (state == nullptr)
    return nullptr;
  if (newSize == 0)
  {
    if (pointer != nullptr)
    {
      if (oldSize <= state->bytes)
        state->bytes -= oldSize;
      else
        state->bytes = 0;
      std::free(pointer);
    }
    return nullptr;
  }
  const std::size_t previous = pointer == nullptr ? 0 : oldSize;
  if (newSize > previous)
  {
    const std::size_t growth = newSize - previous;
    if (state->limitEnabled && (growth > state->limit || state->bytes > state->limit - growth))
    {
      state->limitHit = true;
      return nullptr;
    }
  }
  void* result = std::realloc(pointer, newSize);
  if (result == nullptr)
    return nullptr;
  if (newSize >= previous)
  {
    state->bytes += newSize - previous;
    if (state->bytes > state->peak)
      state->peak = state->bytes;
  }
  else
  {
    state->bytes -= previous - newSize;
  }
  return result;
}

Core::Status LuauValidationError(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::move(code), std::move(message));
}

Core::Status LuauResourceError(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, std::move(code), std::move(message));
}

std::string LuauBoundedExcerpt(std::string_view text, std::size_t limit)
{
  if (limit == 0)
    return {};
  const std::size_t count = std::min(text.size(), limit);
  std::string out;
  out.reserve(count);
  for (std::size_t index = 0; index < count; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    out.push_back(Core::IsAsciiControl(value) ? ' ' : static_cast<char>(value));
  }
  return out;
}

void LuauRemoveGlobal(lua_State* vm, const char* name)
{
  lua_pushnil(vm);
  lua_setfield(vm, LUA_GLOBALSINDEX, name);
}

Core::Status CreateSandboxedLuauVM(LuauAllocState& alloc, const LuauVMSetup& setup, lua_State*& out)
{
  out = nullptr;
  lua_State* vm = nullptr;
  try
  {
    vm = lua_newstate(&LuauTrackedAlloc, &alloc);
  }
  catch (const std::exception&)
  {
    vm = nullptr;
  }
  if (vm == nullptr)
    return LuauResourceError("script.memory_budget_exhausted", "Unable to allocate the Luau VM state");
  try
  {
    luaL_openlibs(vm);
    for (const char* name : {"os", "debug", "print", "gcinfo", "getfenv", "setfenv", "newproxy", "load", "loadstring",
                             "dofile", "loadfile", "require", "collectgarbage", "module"})
      LuauRemoveGlobal(vm, name);
    lua_getglobal(vm, "math");
    if (lua_istable(vm, -1))
    {
      for (const char* name : {"random", "randomseed", "noise"})
      {
        lua_pushnil(vm);
        lua_setfield(vm, -2, name);
      }
    }
    lua_pop(vm, 1);
    luaL_sandbox(vm);
    lua_Callbacks* callbacks = lua_callbacks(vm);
    callbacks->userdata = setup.callbacksUserdata;
    callbacks->interrupt = setup.interrupt;
    alloc.limit = setup.maxMemoryBytes;
    alloc.limitEnabled = true;
    if (alloc.bytes > alloc.limit)
    {
      const Core::Status status = LuauResourceError("script.memory_budget_exhausted",
                                                    "Luau VM initialization exceeds the configured memory budget");
      lua_close(vm);
      return status;
    }
  }
  catch (const std::exception&)
  {
    try
    {
      lua_close(vm);
    }
    catch (const std::exception&)
    {
    }
    return LuauValidationError("script.vm_init_failed", "Luau VM initialization failed");
  }
  out = vm;
  return Core::Status::Ok();
}

Core::Status CompileLuauSource(std::string_view source, const ExecutionLimits& limits, std::vector<char>& bytecode)
{
  bytecode.clear();
  if (source.size() > limits.maxSourceBytes)
    return LuauResourceError("script.source_limit_exceeded", "Script source exceeds the configured byte limit");
  lua_CompileOptions options{};
  options.optimizationLevel = 1;
  options.debugLevel = 1;
  std::size_t compiledSize = 0;
  char* raw = nullptr;
  try
  {
    raw = luau_compile(source.data(), source.size(), &options, &compiledSize);
  }
  catch (const std::exception&)
  {
    raw = nullptr;
  }
  if (raw == nullptr)
    return LuauResourceError("script.compiled_limit_exceeded", "Luau compiler did not return a compiled artifact");
  const std::unique_ptr<char, void (*)(void*)> guard(raw, &std::free);
  if (compiledSize == 0)
    return LuauValidationError("script.compile_failed", "Luau compiler returned an empty artifact");
  if (raw[0] == 0)
  {
    const std::string_view rawMessage(raw + 1, compiledSize > 1 ? compiledSize - 1 : 0);
    const std::string message = LuauBoundedExcerpt(rawMessage, limits.maxDiagnosticLength);
    return LuauValidationError("script.compile_failed", message.empty() ? "Luau compilation failed" : message);
  }
  if (compiledSize > limits.maxCompiledBytes)
    return LuauResourceError("script.compiled_limit_exceeded", "Compiled script artifact exceeds the configured limit");
  bytecode.assign(raw, raw + compiledSize);
  return Core::Status::Ok();
}

} // namespace CT::Scripting::Detail
