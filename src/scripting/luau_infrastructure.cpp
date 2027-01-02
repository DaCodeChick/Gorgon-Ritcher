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

namespace ct::scripting::detail
{

void* luau_tracked_alloc(void* userdata, void* pointer, std::size_t old_size, std::size_t new_size) noexcept
{
  LuauAllocState* state = static_cast<LuauAllocState*>(userdata);
  if (state == nullptr)
    return nullptr;
  if (new_size == 0)
  {
    if (pointer != nullptr)
    {
      if (old_size <= state->bytes)
        state->bytes -= old_size;
      else
        state->bytes = 0;
      std::free(pointer);
    }
    return nullptr;
  }
  const std::size_t previous = pointer == nullptr ? 0 : old_size;
  if (new_size > previous)
  {
    const std::size_t growth = new_size - previous;
    if (state->limit_enabled && (growth > state->limit || state->bytes > state->limit - growth))
    {
      state->limit_hit = true;
      return nullptr;
    }
  }
  void* result = std::realloc(pointer, new_size);
  if (result == nullptr)
    return nullptr;
  if (new_size >= previous)
  {
    state->bytes += new_size - previous;
    if (state->bytes > state->peak)
      state->peak = state->bytes;
  }
  else
  {
    state->bytes -= previous - new_size;
  }
  return result;
}

core::Status luau_validation_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

core::Status luau_resource_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, std::move(code), std::move(message));
}

std::string luau_bounded_excerpt(std::string_view text, std::size_t limit)
{
  if (limit == 0)
    return {};
  const std::size_t count = std::min(text.size(), limit);
  std::string out;
  out.reserve(count);
  for (std::size_t index = 0; index < count; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    out.push_back(core::is_ascii_control(value) ? ' ' : static_cast<char>(value));
  }
  return out;
}

void luau_remove_global(lua_State* vm, const char* name)
{
  lua_pushnil(vm);
  lua_setfield(vm, LUA_GLOBALSINDEX, name);
}

core::Status create_sandboxed_luau_vm(LuauAllocState& alloc, const LuauVmSetup& setup, lua_State*& out)
{
  out = nullptr;
  lua_State* vm = nullptr;
  try
  {
    vm = lua_newstate(&luau_tracked_alloc, &alloc);
  }
  catch (const std::exception&)
  {
    vm = nullptr;
  }
  if (vm == nullptr)
    return luau_resource_error("script.memory_budget_exhausted", "Unable to allocate the Luau VM state");
  try
  {
    luaL_openlibs(vm);
    for (const char* name : {"os", "debug", "print", "gcinfo", "getfenv", "setfenv", "newproxy", "load", "loadstring",
                             "dofile", "loadfile", "require", "collectgarbage", "module"})
      luau_remove_global(vm, name);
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
    callbacks->userdata = setup.callbacks_userdata;
    callbacks->interrupt = setup.interrupt;
    alloc.limit = setup.max_memory_bytes;
    alloc.limit_enabled = true;
    if (alloc.bytes > alloc.limit)
    {
      const core::Status status = luau_resource_error("script.memory_budget_exhausted",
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
    return luau_validation_error("script.vm_init_failed", "Luau VM initialization failed");
  }
  out = vm;
  return core::Status::ok();
}

core::Status compile_luau_source(std::string_view source, const ExecutionLimits& limits, std::vector<char>& bytecode)
{
  bytecode.clear();
  if (source.size() > limits.max_source_bytes)
    return luau_resource_error("script.source_limit_exceeded", "Script source exceeds the configured byte limit");
  lua_CompileOptions options{};
  options.optimizationLevel = 1;
  options.debugLevel = 1;
  std::size_t compiled_size = 0;
  char* raw = nullptr;
  try
  {
    raw = luau_compile(source.data(), source.size(), &options, &compiled_size);
  }
  catch (const std::exception&)
  {
    raw = nullptr;
  }
  if (raw == nullptr)
    return luau_resource_error("script.compiled_limit_exceeded", "Luau compiler did not return a compiled artifact");
  const std::unique_ptr<char, void (*)(void*)> guard(raw, &std::free);
  if (compiled_size == 0)
    return luau_validation_error("script.compile_failed", "Luau compiler returned an empty artifact");
  if (raw[0] == 0)
  {
    const std::string_view raw_message(raw + 1, compiled_size > 1 ? compiled_size - 1 : 0);
    const std::string message = luau_bounded_excerpt(raw_message, limits.max_diagnostic_length);
    return luau_validation_error("script.compile_failed", message.empty() ? "Luau compilation failed" : message);
  }
  if (compiled_size > limits.max_compiled_bytes)
    return luau_resource_error("script.compiled_limit_exceeded",
                               "Compiled script artifact exceeds the configured limit");
  bytecode.assign(raw, raw + compiled_size);
  return core::Status::ok();
}

} // namespace ct::scripting::detail
