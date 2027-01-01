#include <ct/core/ascii.hpp>
#include <ct/core/hash.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#if defined(LUA_USE_LONGJMP) && LUA_USE_LONGJMP
#  error "ct::scripting requires a Luau VM built with C++ exception error handling"
#endif

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ct::scripting
{

namespace
{

struct AllocState final
{
  std::size_t bytes{0};
  std::size_t peak{0};
  std::size_t limit{0};
  bool limit_enabled{false};
  bool limit_hit{false};
};

void* tracked_alloc(void* userdata, void* pointer, std::size_t old_size, std::size_t new_size) noexcept
{
  AllocState* state = static_cast<AllocState*>(userdata);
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

struct CapabilityName final
{
  Capability capability;
  const char* token;
};

constexpr CapabilityName kCapabilityNames[] = {
  {Capability::time_read, "time.read"},     {Capability::state_read, "state.read"},
  {Capability::state_write, "state.write"}, {Capability::actor_inspect, "actor.inspect"},
  {Capability::rng_draw, "rng.draw"},       {Capability::wait_request, "wait.request"},
  {Capability::event_emit, "event.emit"},   {Capability::field_read, "field.read"},
  {Capability::field_write, "field.write"}, {Capability::presentation_emit, "presentation.emit"},
  {Capability::rules_hook, "rules.hook"},
};

core::Status script_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

core::Status script_refused(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::refused, std::move(code), std::move(message));
}

core::Status script_resource(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, std::move(code), std::move(message));
}

std::string bounded_excerpt(std::string_view text, std::size_t limit)
{
  if (limit == 0)
    return {};
  const std::size_t count = std::min(text.size(), limit);
  std::string out;
  out.reserve(count);
  for (std::size_t index = 0; index < count; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (core::is_ascii_control(value))
      out.push_back(' ');
    else
      out.push_back(static_cast<char>(value));
  }
  return out;
}

std::string first_status_message(const core::Status& status)
{
  const auto& diagnostics = status.diagnostics();
  if (diagnostics.empty())
    return "host operation failed";
  return diagnostics.front().message;
}

std::string first_status_code(const core::Status& status)
{
  const auto& diagnostics = status.diagnostics();
  if (diagnostics.empty())
    return "script.host_error";
  return diagnostics.front().code;
}

std::int64_t clamp_to_i64(std::uint64_t value) noexcept
{
  if (std::in_range<std::int64_t>(value))
    return static_cast<std::int64_t>(value);
  return std::numeric_limits<std::int64_t>::max();
}

std::string append_canonical(std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string out;
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (core::is_ascii_printable(value) && character != '\\' && character != ' ')
      out.push_back(character);
    else
    {
      out += "\\x";
      out.push_back(digits[(value >> 4u) & 0x0Fu]);
      out.push_back(digits[value & 0x0Fu]);
    }
  }
  return out;
}

std::uint32_t line_from_message(std::string_view message)
{
  for (std::size_t index = 0; index + 2u < message.size(); ++index)
  {
    if (message[index] != ':')
      continue;
    const char* const begin = message.data() + index + 1u;
    const char* const end = message.data() + message.size();
    std::uint32_t value = 0;
    const auto result = std::from_chars(begin, end, value, 10);
    if (result.ec == std::errc{} && result.ptr != begin && result.ptr < end && *result.ptr == ':')
      return value;
  }
  return 0;
}

} // namespace

const char* to_string(Capability capability) noexcept
{
  for (const CapabilityName& entry : kCapabilityNames)
    if (entry.capability == capability)
      return entry.token;
  return "time.read";
}

std::optional<Capability> capability_from_token(std::string_view token) noexcept
{
  for (const CapabilityName& entry : kCapabilityNames)
    if (token == entry.token)
      return entry.capability;
  return std::nullopt;
}

const char* to_string(ContextState state) noexcept
{
  switch (state)
  {
    case ContextState::queued:
      return "queued";
    case ContextState::running:
      return "running";
    case ContextState::waiting:
      return "waiting";
    case ContextState::completed:
      return "completed";
    case ContextState::failed:
      return "failed";
    case ContextState::cancelled:
      return "cancelled";
    case ContextState::invalidated:
      return "invalidated";
  }
  return "queued";
}

/// @cond INTERNAL
struct EventRuntime::Impl final
{
  struct CompiledScript final
  {
    content::ContentId script_id{};
    std::string source_path{};
    std::string entry{};
    std::string chunkname{};
    CapabilityMask requested_mask{0};
    std::uint32_t host_api_version{1};
    std::vector<char> bytecode{};
  };

  struct Lifetime final
  {
  };

  struct Context final
  {
    Impl* owner{nullptr};
    ContextId id{0};
    ContextState state{ContextState::queued};
    content::ContentId event_id{};
    content::ContentId script_id{};
    std::string trigger{};
    const CompiledScript* compiled{nullptr};
    bool has_actor{false};
    sim::EntityId actor{};
    std::uint64_t created_tick{0};
    std::uint64_t wait_deadline{0};
    std::uint32_t nesting_depth{0};
    CapabilityMask capabilities{0};
    std::uint64_t resumes{0};
    std::uint64_t safepoints_total{0};
    std::uint64_t steps_resume{0};
    std::uint64_t host_calls{0};
    int thread_ref{LUA_NOREF};
    lua_State* thread{nullptr};
    bool thread_prepared{false};
    bool wait_requested{false};
    bool probe{false};
    bool prepare_phase{false};
    std::string abort_code{};
    std::string abort_message{};
    std::uint32_t abort_line{0};
    std::string diagnostic_code{};
    std::string diagnostic_message{};
    std::uint32_t diagnostic_line{0};
    core::Fnv1a64 ledger_hash{};
  };

  const content::ResolvedContent* resolved{nullptr};
  sim::Simulation* simulation{nullptr};
  HostCallbacks host{};
  ExecutionLimits limits{};
  AllocState alloc{};
  lua_State* vm{nullptr};
  std::shared_ptr<Lifetime> lifetime{};
  std::map<std::string, const content::EventDefinition*> events{};
  std::map<content::ContentId, CompiledScript> compiled{};
  std::map<content::ContentId, CapabilityMask> grants{};
  std::map<ContextId, std::unique_ptr<Context>> contexts{};
  ContextId next_context_id{1};
  Context* active{nullptr};
  sim::SimulationContext* simulation_context{nullptr};
  std::vector<ContextId>* worklist{nullptr};
  ContextId last_resumed_context_id{0};

  Impl() = default;
  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;

  ~Impl()
  {
    if (vm != nullptr)
    {
      lua_close(vm);
      vm = nullptr;
    }
  }

  static void interrupt_callback(lua_State* L, int gc);
  static int host_time(lua_State* L);
  static int host_counter(lua_State* L);
  static int host_flag(lua_State* L);
  static int host_set_counter(lua_State* L);
  static int host_set_flag(lua_State* L);
  static int host_actor(lua_State* L);
  static int host_random(lua_State* L);
  static int host_wait(lua_State* L);
  static int host_emit(lua_State* L);
  static int host_field_place(lua_State* L);
  static int host_field_leader(lua_State* L);
  static int host_field_object_solid(lua_State* L);
  static int host_field_object_present(lua_State* L);
  static int host_field_actor_present(lua_State* L);
  static int host_field_set_object_solid(lua_State* L);
  static int host_presentation_emit(lua_State* L);

  static Context* context_upvalue(lua_State* L) noexcept
  {
    return static_cast<Context*>(lua_touserdata(L, lua_upvalueindex(1)));
  }

  static int guarded(lua_State* L, int (Impl::*operation)(Context*, lua_State*))
  {
    Context* context = context_upvalue(L);
    if (context == nullptr || context->owner == nullptr)
    {
      luaL_error(L, "script host context is unavailable");
      return 0;
    }
    Impl* impl = context->owner;
    if (!context->abort_code.empty())
    {
      luaL_error(L, "script execution aborted");
      return 0;
    }
    return (impl->*operation)(context, L);
  }

  int current_line(lua_State* L) const
  {
    for (int level = 0; level <= 2; ++level)
    {
      lua_Debug debug{};
      if (lua_getinfo(L, level, "l", &debug) != 0 && debug.currentline > 0)
        return debug.currentline;
    }
    return 0;
  }

  void record_trace(sim::TraceEventKind kind, std::string_view label, std::int64_t value)
  {
    if (simulation_context != nullptr)
    {
      simulation_context->record(kind, label, value);
      return;
    }
    if (simulation != nullptr)
      simulation->record_trace_event(kind, label, value);
  }

  bool tracing_enabled() const noexcept
  {
    if (simulation_context != nullptr)
      return simulation_context->tracing_enabled();
    return simulation != nullptr && simulation->trace_options().enabled;
  }

  void trace_denied(Capability capability, ContextId id)
  {
    if (!tracing_enabled())
      return;
    std::string label = "capability:";
    label += to_string(capability);
    record_trace(sim::TraceEventKind::capability_denied, label, clamp_to_i64(id));
  }

  void trace_budget(std::string_view resource, ContextId id)
  {
    if (!tracing_enabled())
      return;
    record_trace(sim::TraceEventKind::budget_exhausted, resource, clamp_to_i64(id));
  }

  void trace_host(std::string_view label, std::int64_t value)
  {
    if (!tracing_enabled())
      return;
    record_trace(sim::TraceEventKind::host_operation, label, value);
  }

  [[noreturn]] void raise_host_error(lua_State* L, Context* context, std::string code, std::string message,
                                     std::uint32_t line)
  {
    if (context->abort_code.empty())
    {
      context->abort_code = std::move(code);
      context->abort_message = bounded_excerpt(message, limits.max_diagnostic_length);
      context->abort_line = line;
    }
    luaL_error(L, "script host operation refused");
    std::abort();
  }

  void require_capability(lua_State* L, Context* context, Capability capability, const char* operation)
  {
    if (context->probe || context->prepare_phase || context->state != ContextState::running ||
        simulation_context == nullptr)
    {
      raise_host_error(L, context, "script.host_unavailable",
                       std::string("Host operation '") + operation + "' is not available in this execution phase", 0);
    }
    if ((context->capabilities & capability_bit(capability)) == 0)
    {
      trace_denied(capability, context->id);
      raise_host_error(L, context, "capability.denied",
                       std::string("Script does not hold capability '") + to_string(capability) + "'",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    if (context->host_calls >= static_cast<std::uint64_t>(limits.max_host_calls))
    {
      trace_budget("host_calls", context->id);
      raise_host_error(L, context, "script.host_call_budget_exhausted",
                       "Host call budget for this execution context is exhausted",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    ++context->host_calls;
  }

  static void remove_global(lua_State* L, const char* name)
  {
    lua_pushnil(L);
    lua_setfield(L, LUA_GLOBALSINDEX, name);
  }

  core::Status initialize_vm()
  {
    try
    {
      vm = lua_newstate(&tracked_alloc, &alloc);
    }
    catch (const std::exception&)
    {
      vm = nullptr;
    }
    if (vm == nullptr)
      return script_resource("script.memory_budget_exhausted", "Unable to allocate the Luau VM state");
    try
    {
      luaL_openlibs(vm);
      for (const char* name : {"os", "debug", "print", "gcinfo", "getfenv", "setfenv", "newproxy", "load", "loadstring",
                               "dofile", "loadfile", "require", "collectgarbage", "module"})
        remove_global(vm, name);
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
      callbacks->userdata = this;
      callbacks->interrupt = &Impl::interrupt_callback;
      alloc.limit = limits.max_memory_bytes;
      alloc.limit_enabled = true;
      if (alloc.bytes > alloc.limit)
        return script_resource("script.memory_budget_exhausted",
                               "Luau VM initialization exceeds the configured memory budget");
    }
    catch (const std::exception&)
    {
      return script_error("script.vm_init_failed", "Luau VM library initialization failed");
    }
    return core::Status::ok();
  }

  std::string error_message(lua_State* L) const
  {
    if (lua_gettop(L) > 0 && lua_type(L, -1) == LUA_TSTRING)
    {
      std::size_t length = 0;
      const char* text = lua_tolstring(L, -1, &length);
      if (text != nullptr)
        return bounded_excerpt(std::string_view(text, length), limits.max_diagnostic_length);
    }
    return "Luau execution failed";
  }

  std::uint32_t error_line(lua_State* L, std::string_view message) const
  {
    for (int level = 0; level <= 2; ++level)
    {
      lua_Debug debug{};
      if (lua_getinfo(L, level, "l", &debug) != 0 && debug.currentline > 0)
        return static_cast<std::uint32_t>(debug.currentline);
    }
    return line_from_message(message);
  }

  void install_host_table(lua_State* L, Context* context)
  {
    lua_newtable(L);
    auto add = [&](const char* name, lua_CFunction function)
    {
      lua_pushlightuserdata(L, context);
      lua_pushcclosure(L, function, name, 1);
      lua_setfield(L, -2, name);
    };
    add("time", &Impl::host_time);
    add("counter", &Impl::host_counter);
    add("flag", &Impl::host_flag);
    add("set_counter", &Impl::host_set_counter);
    add("set_flag", &Impl::host_set_flag);
    add("actor", &Impl::host_actor);
    add("random", &Impl::host_random);
    add("wait", &Impl::host_wait);
    add("emit", &Impl::host_emit);
    if (context->compiled != nullptr && context->compiled->host_api_version >= 2u && host.field_place != nullptr &&
        host.field_leader != nullptr && host.field_object_solid != nullptr && host.field_object_present != nullptr &&
        host.field_actor_present != nullptr && host.field_set_object_solid != nullptr)
    {
      lua_newtable(L);
      add("place", &Impl::host_field_place);
      add("leader", &Impl::host_field_leader);
      add("object_solid", &Impl::host_field_object_solid);
      add("object_present", &Impl::host_field_object_present);
      add("actor_present", &Impl::host_field_actor_present);
      add("set_object_solid", &Impl::host_field_set_object_solid);
      lua_setreadonly(L, -1, 1);
      lua_setfield(L, -2, "field");
    }
    if (context->compiled != nullptr && context->compiled->host_api_version >= 3u && host.presentation_emit != nullptr)
    {
      lua_newtable(L);
      add("emit", &Impl::host_presentation_emit);
      lua_setreadonly(L, -1, 1);
      lua_setfield(L, -2, "presentation");
    }
    lua_setreadonly(L, -1, 1);
    lua_setfield(L, LUA_GLOBALSINDEX, "host");
  }

  void prepare_thread_environment(lua_State* L, Context* context)
  {
    luaL_sandboxthread(L);
    lua_setsafeenv(L, LUA_GLOBALSINDEX, 0);
    install_host_table(L, context);
    lua_setsafeenv(L, LUA_GLOBALSINDEX, 1);
  }

  bool push_entry_function(lua_State* L, std::string_view entry)
  {
    const std::size_t first_dot = entry.find('.');
    const std::string_view first = entry.substr(0, first_dot == std::string_view::npos ? entry.size() : first_dot);
    std::string name(first);
    lua_getfield(L, LUA_GLOBALSINDEX, name.c_str());
    if (first_dot == std::string_view::npos)
    {
      if (!lua_isfunction(L, -1))
      {
        lua_pop(L, 1);
        return false;
      }
      return true;
    }
    if (!lua_istable(L, -1))
    {
      lua_pop(L, 1);
      return false;
    }
    std::size_t start = first_dot + 1u;
    while (start <= entry.size())
    {
      const std::size_t dot = entry.find('.', start);
      const std::size_t end = dot == std::string_view::npos ? entry.size() : dot;
      name.assign(entry.substr(start, end - start));
      lua_getfield(L, -1, name.c_str());
      lua_remove(L, -2);
      if (dot == std::string_view::npos)
      {
        if (!lua_isfunction(L, -1))
        {
          lua_pop(L, 1);
          return false;
        }
        return true;
      }
      if (!lua_istable(L, -1))
      {
        lua_pop(L, 1);
        return false;
      }
      start = dot + 1u;
    }
    lua_pop(L, 1);
    return false;
  }

  core::Status run_top_level(Context& context, lua_State* loader, const CompiledScript& script, std::uint32_t& line)
  {
    if (loader == nullptr)
      return script_error("script.load_failed", "Script loader thread is unavailable");
    int load_status = 0;
    try
    {
      load_status = luau_load(loader, script.chunkname.c_str(), script.bytecode.data(), script.bytecode.size(), 0);
    }
    catch (const std::exception&)
    {
      if (alloc.limit_hit)
        return script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return script_error("script.load_failed", "Luau bytecode loading failed");
    }
    if (load_status != 0)
    {
      const std::string message = error_message(loader);
      line = error_line(loader, message);
      if (alloc.limit_hit || load_status == LUA_ERRMEM)
        return script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return script_error("script.load_failed", message);
    }
    context.prepare_phase = true;
    int call_status = 0;
    try
    {
      call_status = lua_pcall(loader, 0, 0, 0);
    }
    catch (const std::exception&)
    {
      context.prepare_phase = false;
      if (alloc.limit_hit)
        return script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return script_error("script.load_failed", "Luau module loading failed");
    }
    context.prepare_phase = false;
    if (alloc.limit_hit)
      return script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
    if (!context.abort_code.empty())
    {
      line = context.abort_line;
      return script_error(context.abort_code, context.abort_message);
    }
    if (call_status != 0)
    {
      const std::string message = error_message(loader);
      line = error_line(loader, message);
      if (call_status == LUA_ERRMEM)
        return script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return script_error("script.load_failed", message);
    }
    return core::Status::ok();
  }

  core::Status probe_script(const CompiledScript& script)
  {
    if (vm == nullptr)
      return script_error("script.vm_unavailable", "Luau VM is unavailable");
    const int base_top = lua_gettop(vm);
    Context probe;
    probe.owner = this;
    probe.probe = true;
    probe.state = ContextState::running;
    probe.script_id = script.script_id;
    probe.trigger = "probe";
    probe.compiled = &script;
    Context* previous_active = active;
    active = &probe;
    alloc.limit_hit = false;
    core::Status status = core::Status::ok();
    try
    {
      lua_State* loader = lua_newthread(vm);
      if (loader == nullptr)
      {
        status = script_resource("script.memory_budget_exhausted", "Unable to allocate a Luau loader thread");
      }
      else
      {
        prepare_thread_environment(loader, &probe);
        std::uint32_t line = 0;
        status = run_top_level(probe, loader, script, line);
        if (status && !push_entry_function(loader, script.entry))
          status =
            script_error("script.invalid_entry", "Entry function '" + script.entry + "' is not defined by script '" +
                                                   script.script_id.canonical() + "'");
      }
    }
    catch (const std::exception&)
    {
      if (alloc.limit_hit)
        status = script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted while validating");
      else
        status = script_error("script.load_failed", "Luau module validation failed");
    }
    lua_settop(vm, base_top);
    active = previous_active;
    return status;
  }

  core::Status prepare_execution(Context& context)
  {
    if (context.compiled == nullptr || vm == nullptr)
      return script_error("script.load_failed", "Compiled script artifact is unavailable");
    const int base_top = lua_gettop(vm);
    alloc.limit_hit = false;
    core::Status status = core::Status::ok();
    try
    {
      lua_State* loader = lua_newthread(vm);
      if (loader == nullptr)
      {
        status = script_resource("script.memory_budget_exhausted", "Unable to allocate a Luau loader thread");
      }
      else
      {
        prepare_thread_environment(loader, &context);
        std::uint32_t line = 0;
        status = run_top_level(context, loader, *context.compiled, line);
        if (!status && context.abort_line == 0)
          context.abort_line = line;
        if (status)
        {
          if (!push_entry_function(loader, context.compiled->entry))
          {
            status = script_error("script.invalid_entry", "Entry function '" + context.compiled->entry +
                                                            "' is not defined by script '" +
                                                            context.script_id.canonical() + "'");
          }
          else
          {
            lua_State* coroutine = lua_newthread(vm);
            if (coroutine == nullptr)
            {
              status = script_resource("script.memory_budget_exhausted", "Unable to allocate a Luau execution thread");
            }
            else
            {
              prepare_thread_environment(coroutine, &context);
              lua_xmove(loader, coroutine, 1);
              context.thread = coroutine;
              context.thread_ref = lua_ref(vm, -1);
              context.thread_prepared = true;
            }
          }
        }
      }
    }
    catch (const std::exception&)
    {
      if (alloc.limit_hit)
        status = script_resource("script.memory_budget_exhausted", "Luau memory budget was exhausted while loading");
      else
        status = script_error("script.load_failed", "Luau module loading failed");
      context.thread = nullptr;
      context.thread_ref = LUA_NOREF;
      context.thread_prepared = false;
    }
    lua_settop(vm, base_top);
    return status;
  }

  void release_thread(Context& context)
  {
    if (vm != nullptr && context.thread_ref > LUA_REFNIL)
    {
      try
      {
        lua_unref(vm, context.thread_ref);
      }
      catch (const std::exception&)
      {
      }
    }
    context.thread_ref = LUA_NOREF;
    context.thread = nullptr;
    context.thread_prepared = false;
  }

  void record_context_terminal(const Context& context, sim::TraceEventKind kind, std::string_view code)
  {
    if (!tracing_enabled())
      return;
    std::string label = context.trigger;
    if (!code.empty())
    {
      label.push_back(':');
      label += code;
    }
    record_trace(kind, label, clamp_to_i64(context.id));
  }

  void finish_failure(Context& context, std::string code, std::string message, std::uint32_t line)
  {
    context.state = ContextState::failed;
    context.wait_requested = false;
    context.wait_deadline = 0;
    context.diagnostic_code = std::move(code);
    context.diagnostic_message = bounded_excerpt(message, limits.max_diagnostic_length);
    context.diagnostic_line = line;
    release_thread(context);
    record_context_terminal(context, sim::TraceEventKind::event_failed, context.diagnostic_code);
  }

  void finish_completion(Context& context)
  {
    context.state = ContextState::completed;
    context.wait_requested = false;
    context.wait_deadline = 0;
    context.diagnostic_code.clear();
    context.diagnostic_message.clear();
    context.diagnostic_line = 0;
    release_thread(context);
    record_context_terminal(context, sim::TraceEventKind::event_completed, {});
  }

  void invalidate_context(Context& context, std::string code, std::string message)
  {
    context.state = ContextState::invalidated;
    context.wait_requested = false;
    context.wait_deadline = 0;
    context.diagnostic_code = std::move(code);
    context.diagnostic_message = bounded_excerpt(message, limits.max_diagnostic_length);
    release_thread(context);
    record_context_terminal(context, sim::TraceEventKind::context_invalidated, context.diagnostic_code);
  }

  void prune_terminal_contexts()
  {
    while (contexts.size() >= limits.max_contexts)
    {
      auto oldest = contexts.end();
      for (auto iterator = contexts.begin(); iterator != contexts.end(); ++iterator)
      {
        const Context& context = *iterator->second;
        const bool terminal = context.state == ContextState::completed || context.state == ContextState::failed ||
                              context.state == ContextState::cancelled || context.state == ContextState::invalidated;
        if (!terminal)
          continue;
        oldest = iterator;
        break;
      }
      if (oldest == contexts.end())
        return;
      contexts.erase(oldest);
    }
  }

  void queue_context(const content::EventDefinition& event, bool has_actor, sim::EntityId actor, std::uint32_t depth,
                     ContextId& out)
  {
    if (contexts.size() >= limits.max_contexts)
      prune_terminal_contexts();
    auto script_iterator = compiled.find(event.script.target);
    if (script_iterator == compiled.end())
      throw std::runtime_error("compiled script is unavailable for event");
    auto context = std::make_unique<Context>();
    context->owner = this;
    context->id = next_context_id++;
    context->state = ContextState::queued;
    context->event_id = event.id;
    context->script_id = script_iterator->first;
    context->trigger = event.trigger;
    context->compiled = &script_iterator->second;
    context->has_actor = has_actor;
    context->actor = actor;
    context->created_tick = simulation_context != nullptr ? simulation_context->tick_index()
                                                          : (simulation != nullptr ? simulation->current_tick() : 0);
    context->nesting_depth = depth;
    const auto grant = grants.find(event.script.target);
    const CapabilityMask grant_mask = grant == grants.end() ? 0 : grant->second;
    context->capabilities = script_iterator->second.requested_mask & grant_mask;
    const ContextId id = context->id;
    contexts.emplace(id, std::move(context));
    out = id;
    if (tracing_enabled())
    {
      record_trace(sim::TraceEventKind::context_created, event.trigger, clamp_to_i64(id));
      record_trace(sim::TraceEventKind::invocation_queued, event.trigger, clamp_to_i64(id));
    }
    if (worklist != nullptr)
      worklist->push_back(id);
  }

  core::Status enqueue_trigger(std::string_view trigger, bool has_actor, sim::EntityId actor, std::uint32_t depth,
                               ContextId& out)
  {
    const auto iterator = events.find(std::string(trigger));
    if (iterator == events.end())
      return script_refused("event.unknown_trigger", "Unknown event trigger '" + std::string(trigger) + "'");
    const content::EventDefinition& event = *iterator->second;
    if (event.context == content::EventContextKind::actor && !has_actor)
      return script_refused("event.actor_required", "Actor-scoped event '" + event.trigger + "' requires a live actor");
    if (event.context == content::EventContextKind::campaign && has_actor)
      return script_refused("event.actor_not_allowed",
                            "Campaign-scoped event '" + event.trigger + "' does not accept an actor");
    if (has_actor && (simulation == nullptr || !simulation->entities().is_alive(actor)))
      return script_error("event.invalid_actor", "Actor handle is not a live entity of this session");
    if (static_cast<std::size_t>(depth) > limits.max_nesting_depth)
      return script_resource("script.nesting_budget_exhausted", "Nested event invocation depth is exhausted");
    if (contexts.size() >= limits.max_contexts)
      prune_terminal_contexts();
    if (contexts.size() >= limits.max_contexts || limits.max_contexts == 0)
      return script_resource("script.context_limit_exceeded", "Execution context limit is exhausted");
    try
    {
      queue_context(event, has_actor, actor, depth, out);
    }
    catch (const std::exception&)
    {
      return script_error("script.load_failed", "Unable to create execution context");
    }
    return core::Status::ok();
  }

  void resume_context(Context& context, sim::SimulationContext& sim_ctx)
  {
    context.state = ContextState::running;
    context.wait_requested = false;
    context.wait_deadline = 0;
    context.steps_resume = 0;
    context.prepare_phase = false;
    context.abort_code.clear();
    context.abort_message.clear();
    context.abort_line = 0;
    alloc.limit_hit = false;
    simulation_context = &sim_ctx;
    Context* previous_active = active;
    active = &context;
    if (!context.thread_prepared)
    {
      const core::Status prepared = prepare_execution(context);
      if (!prepared)
      {
        const std::string code = first_status_code(prepared);
        const std::string message = first_status_message(prepared);
        if (code == "script.memory_budget_exhausted")
          trace_budget("memory", context.id);
        active = previous_active;
        finish_failure(context, code, message, context.abort_line);
        simulation_context = nullptr;
        return;
      }
    }
    ++context.resumes;
    int status = LUA_ERRRUN;
    try
    {
      status = lua_resume(context.thread, nullptr, 0);
    }
    catch (const std::exception&)
    {
      status = alloc.limit_hit ? LUA_ERRMEM : LUA_ERRRUN;
    }
    if (alloc.limit_hit || status == LUA_ERRMEM)
    {
      trace_budget("memory", context.id);
      active = previous_active;
      finish_failure(context, "script.memory_budget_exhausted", "Luau VM memory budget was exhausted", 0);
      simulation_context = nullptr;
      return;
    }
    if (!context.abort_code.empty())
    {
      const std::string code = context.abort_code;
      const std::string message = context.abort_message;
      const std::uint32_t line = context.abort_line;
      if (code == "script.step_budget_exhausted")
        trace_budget("safepoints", context.id);
      active = previous_active;
      finish_failure(context, code, message, line);
      simulation_context = nullptr;
      return;
    }
    if (status == LUA_OK)
    {
      active = previous_active;
      finish_completion(context);
      simulation_context = nullptr;
      return;
    }
    if (status == LUA_YIELD)
    {
      active = previous_active;
      if (context.wait_requested && context.state == ContextState::waiting)
      {
        simulation_context = nullptr;
        return;
      }
      finish_failure(context, "script.invalid_yield", "Script yielded without a host wait request", 0);
      simulation_context = nullptr;
      return;
    }
    const std::string message = error_message(context.thread);
    const std::uint32_t line = error_line(context.thread, message);
    active = previous_active;
    finish_failure(context, "script.runtime_error", message, line);
    simulation_context = nullptr;
  }

  core::Status run_tick(sim::SimulationContext& sim_ctx)
  {
    if (contexts.empty())
      return core::Status::ok();
    simulation_context = &sim_ctx;
    const sim::Tick tick = sim_ctx.tick_index();
    for (auto& [id, context_ptr] : contexts)
    {
      (void)id;
      Context& context = *context_ptr;
      if (!context.has_actor || simulation->entities().is_alive(context.actor))
        continue;
      if (context.state == ContextState::queued || context.state == ContextState::waiting)
        invalidate_context(context, "actor.invalidated", "Actor subject was destroyed before resumption");
    }
    std::vector<ContextId> ready;
    for (const auto& [id, context] : contexts)
      if (context->state == ContextState::queued ||
          (context->state == ContextState::waiting && context->wait_deadline <= tick))
        ready.push_back(id);
    if (!ready.empty())
    {
      const auto start = std::upper_bound(ready.begin(), ready.end(), last_resumed_context_id);
      std::rotate(ready.begin(), start, ready.end());
    }
    std::vector<ContextId> work;
    work.reserve(ready.size());
    for (const ContextId id : ready)
      work.push_back(id);
    std::vector<ContextId>* previous_worklist = worklist;
    worklist = &work;
    std::size_t resumed = 0;
    std::size_t index = 0;
    while (index < work.size() && resumed < limits.max_resumes_per_tick)
    {
      const ContextId id = work[index++];
      const auto iterator = contexts.find(id);
      if (iterator == contexts.end())
        continue;
      Context& context = *iterator->second;
      if (context.state != ContextState::queued && context.state != ContextState::waiting)
        continue;
      if (context.state == ContextState::waiting && context.wait_deadline > tick)
        continue;
      if (context.has_actor && !simulation->entities().is_alive(context.actor))
      {
        invalidate_context(context, "actor.invalidated", "Actor subject was destroyed before resumption");
        continue;
      }
      if (tracing_enabled())
        record_trace(sim::TraceEventKind::context_resumed, context.trigger, clamp_to_i64(context.id));
      last_resumed_context_id = context.id;
      ++resumed;
      resume_context(context, sim_ctx);
    }
    worklist = previous_worklist;
    simulation_context = nullptr;
    return core::Status::ok();
  }

  void append_context_text(std::string& out, const Context& context) const
  {
    out += "context id=";
    out += std::to_string(context.id);
    out += " state=";
    out += to_string(context.state);
    out += " event=";
    out += context.event_id.canonical();
    out += " script=";
    out += context.script_id.canonical();
    out += " trigger=";
    out += append_canonical(context.trigger);
    out += " depth=";
    out += std::to_string(context.nesting_depth);
    out += " actor=";
    if (context.has_actor)
    {
      bool found = false;
      const std::span<const sim::EntityId> alive =
        simulation == nullptr ? std::span<const sim::EntityId>{} : simulation->entities().alive_entities();
      for (std::size_t index = 0; index < alive.size(); ++index)
      {
        if (alive[index] == context.actor)
        {
          out += std::to_string(index);
          found = true;
          break;
        }
      }
      if (!found)
        out += "stale";
    }
    else
    {
      out += "none";
    }
    out += " created=";
    out += std::to_string(context.created_tick);
    out += " deadline=";
    out += std::to_string(context.wait_deadline);
    out += " capabilities=";
    out += std::to_string(context.capabilities);
    out += " resumes=";
    out += std::to_string(context.resumes);
    out += " safepoints=";
    out += std::to_string(context.safepoints_total);
    out += " host_calls=";
    out += std::to_string(context.host_calls);
    out += " diagnostic=";
    out += append_canonical(context.diagnostic_code);
    out += " ledger=";
    out += std::to_string(context.ledger_hash.value());
    out += '\n';
  }

  static EventContextInfo context_info(ContextId id, const Context& context)
  {
    EventContextInfo info;
    info.id = id;
    info.state = context.state;
    info.event_id = context.event_id;
    info.script_id = context.script_id;
    info.trigger = context.trigger;
    if (context.compiled != nullptr)
    {
      info.source_path = context.compiled->source_path;
      info.entry = context.compiled->entry;
    }
    info.has_actor = context.has_actor;
    info.actor = context.actor;
    info.created_tick = context.created_tick;
    info.wait_deadline = context.wait_deadline;
    info.nesting_depth = context.nesting_depth;
    info.capabilities = context.capabilities;
    info.resumes = context.resumes;
    info.safepoints_total = context.safepoints_total;
    info.host_calls = context.host_calls;
    info.diagnostic_code = context.diagnostic_code;
    info.diagnostic_message = context.diagnostic_message;
    info.diagnostic_line = context.diagnostic_line;
    return info;
  }

  static void mix_semantic(Context& context, std::string_view operation, std::string_view key,
                           std::int64_t value) noexcept
  {
    context.ledger_hash.update(operation);
    context.ledger_hash.update("|");
    context.ledger_hash.update(key);
    context.ledger_hash.update("|");
    const std::string number = std::to_string(value);
    context.ledger_hash.update(number);
    context.ledger_hash.update(";");
  }

  bool read_content_id_argument(lua_State* L, Context* context, int index, const char* operation,
                                content::ContentId& out)
  {
    if (lua_type(L, index) != LUA_TSTRING)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' requires a content identity string",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    std::size_t length = 0;
    const char* text = lua_tolstring(L, index, &length);
    if (text == nullptr)
      raise_host_error(L, context, "script.invalid_argument", "Missing content identity argument",
                       static_cast<std::uint32_t>(current_line(L)));
    const core::Status parsed = content::ContentId::parse(std::string_view(text, length), out);
    if (!parsed)
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' received an invalid content identity",
                       static_cast<std::uint32_t>(current_line(L)));
    return true;
  }

  bool read_number_argument(lua_State* L, Context* context, int index, const char* operation, double& out)
  {
    if (lua_type(L, index) != LUA_TNUMBER)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' requires a numeric argument",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    out = lua_tonumber(L, index);
    if (!std::isfinite(out))
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' requires a finite number",
                       static_cast<std::uint32_t>(current_line(L)));
    return true;
  }

  bool read_integer_argument(lua_State* L, Context* context, int index, const char* operation, std::int64_t& out)
  {
    double number = 0;
    read_number_argument(L, context, index, operation, number);
    if (std::trunc(number) != number || number < -9007199254740992.0 || number > 9007199254740992.0)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' requires an exact integer argument",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    out = static_cast<std::int64_t>(number);
    return true;
  }

  int operation_time(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::time_read, "time");
    if (simulation_context == nullptr)
      raise_host_error(L, context, "script.host_unavailable", "Logical time is unavailable", 0);
    const sim::Tick tick = simulation_context->tick_index();
    lua_pushnumber(L, static_cast<double>(tick));
    mix_semantic(*context, "time", "", clamp_to_i64(tick));
    trace_host("time", clamp_to_i64(tick));
    return 1;
  }

  int operation_counter(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::state_read, "counter");
    content::ContentId id;
    read_content_id_argument(L, context, 1, "counter", id);
    std::int64_t value = 0;
    const core::Status status = host.read_counter(host.context, id, value);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    lua_pushnumber(L, static_cast<double>(value));
    mix_semantic(*context, "counter", id.canonical(), value);
    if (tracing_enabled())
    {
      std::string label = "counter:";
      label += id.canonical();
      trace_host(label, value);
    }
    return 1;
  }

  int operation_flag(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::state_read, "flag");
    content::ContentId id;
    read_content_id_argument(L, context, 1, "flag", id);
    bool value = false;
    const core::Status status = host.read_flag(host.context, id, value);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    lua_pushboolean(L, value ? 1 : 0);
    mix_semantic(*context, "flag", id.canonical(), value ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "flag:";
      label += id.canonical();
      trace_host(label, value ? 1 : 0);
    }
    return 1;
  }

  int operation_set_counter(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::state_write, "set_counter");
    content::ContentId id;
    read_content_id_argument(L, context, 1, "set_counter", id);
    std::int64_t value = 0;
    read_integer_argument(L, context, 2, "set_counter", value);
    const core::Status status = host.write_counter(host.context, id, value);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "set_counter", id.canonical(), value);
    if (tracing_enabled())
    {
      std::string label = "set_counter:";
      label += id.canonical();
      trace_host(label, value);
    }
    return 0;
  }

  int operation_set_flag(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::state_write, "set_flag");
    content::ContentId id;
    read_content_id_argument(L, context, 1, "set_flag", id);
    if (lua_type(L, 2) != LUA_TBOOLEAN)
    {
      raise_host_error(L, context, "script.invalid_argument", "Host operation 'set_flag' requires a boolean argument",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    const bool value = lua_toboolean(L, 2) != 0;
    const core::Status status = host.write_flag(host.context, id, value);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "set_flag", id.canonical(), value ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "set_flag:";
      label += id.canonical();
      trace_host(label, value ? 1 : 0);
    }
    return 0;
  }

  std::string read_name_argument(lua_State* L, Context* context, int index, const char* operation)
  {
    if (lua_type(L, index) != LUA_TSTRING)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' requires a name string",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    std::size_t length = 0;
    const char* text = lua_tolstring(L, index, &length);
    if (text == nullptr || length == 0 || length > 128)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       std::string("Host operation '") + operation + "' received an invalid name",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    return std::string(text, length);
  }

  int operation_field_place(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_read, "field.place");
    std::string place;
    const core::Status status = host.field_place(host.context, place);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "field.place", place, 0);
    if (tracing_enabled())
    {
      std::string label = "field.place:";
      label += place;
      trace_host(label, 0);
    }
    lua_pushlstring(L, place.data(), place.size());
    return 1;
  }

  int operation_field_leader(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_read, "field.leader");
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint64_t steps = 0;
    const core::Status status = host.field_leader(host.context, x, y, steps);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    lua_newtable(L);
    lua_pushnumber(L, static_cast<double>(x));
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, static_cast<double>(y));
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, static_cast<double>(steps));
    lua_setfield(L, -2, "steps");
    mix_semantic(*context, "field.leader", std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(steps),
                 0);
    if (tracing_enabled())
    {
      std::string label = "field.leader:" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(steps);
      trace_host(label, 0);
    }
    return 1;
  }

  int operation_field_object_solid(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_read, "field.object_solid");
    const std::string name = read_name_argument(L, context, 1, "field.object_solid");
    bool solid = false;
    const core::Status status = host.field_object_solid(host.context, name, solid);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "field.object_solid:" + name, "value", solid ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "field.object_solid:";
      label += name;
      trace_host(label, solid ? 1 : 0);
    }
    lua_pushboolean(L, solid ? 1 : 0);
    return 1;
  }

  int operation_field_object_present(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_read, "field.object_present");
    const std::string name = read_name_argument(L, context, 1, "field.object_present");
    bool present = false;
    const core::Status status = host.field_object_present(host.context, name, present);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "field.object_present:" + name, "value", present ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "field.object_present:";
      label += name;
      trace_host(label, present ? 1 : 0);
    }
    lua_pushboolean(L, present ? 1 : 0);
    return 1;
  }

  int operation_field_actor_present(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_read, "field.actor_present");
    const std::string name = read_name_argument(L, context, 1, "field.actor_present");
    bool present = false;
    const core::Status status = host.field_actor_present(host.context, name, present);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "field.actor_present:" + name, "value", present ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "field.actor_present:";
      label += name;
      trace_host(label, present ? 1 : 0);
    }
    lua_pushboolean(L, present ? 1 : 0);
    return 1;
  }

  int operation_presentation_emit(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::presentation_emit, "presentation.emit");
    const std::string key = read_name_argument(L, context, 1, "presentation.emit");
    const core::Status token_status = content::validate_capability_token(key);
    if (!token_status)
      raise_host_error(L, context, "script.invalid_argument",
                       "Host operation 'presentation.emit' requires a lowercase dot-separated signal token",
                       static_cast<std::uint32_t>(current_line(L)));
    const core::Status status = host.presentation_emit(host.context, key);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "presentation.emit:" + key, "signal", 0);
    if (tracing_enabled())
    {
      std::string label = "presentation.emit:";
      label += key;
      trace_host(label, 0);
    }
    return 0;
  }

  int operation_field_set_object_solid(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::field_write, "field.set_object_solid");
    const std::string name = read_name_argument(L, context, 1, "field.set_object_solid");
    if (lua_type(L, 2) != LUA_TBOOLEAN)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       "Host operation 'field.set_object_solid' requires a boolean argument",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    const bool solid = lua_toboolean(L, 2) != 0;
    const core::Status status = host.field_set_object_solid(host.context, name, solid);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    mix_semantic(*context, "field.set_object_solid:" + name, "value", solid ? 1 : 0);
    if (tracing_enabled())
    {
      std::string label = "field.set_object_solid:";
      label += name;
      trace_host(label, solid ? 1 : 0);
    }
    return 0;
  }

  int operation_actor(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::actor_inspect, "actor");
    if (!context->has_actor)
      raise_host_error(L, context, "actor.not_scoped", "Host operation 'actor' requires an actor-scoped context",
                       static_cast<std::uint32_t>(current_line(L)));
    sim::EntityPayload payload{};
    bool has_payload = false;
    const core::Status status = host.actor_info(host.context, context->actor, payload, has_payload);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    lua_newtable(L);
    lua_pushnumber(L, static_cast<double>(context->actor.index()));
    lua_setfield(L, -2, "index");
    lua_pushnumber(L, static_cast<double>(context->actor.generation()));
    lua_setfield(L, -2, "generation");
    if (has_payload)
    {
      lua_pushnumber(L, static_cast<double>(payload.tag));
      lua_setfield(L, -2, "tag");
      lua_pushnumber(L, static_cast<double>(payload.value));
      lua_setfield(L, -2, "value");
    }
    bool has_ordinal = false;
    std::int64_t ordinal = 0;
    if (simulation != nullptr)
    {
      const std::span<const sim::EntityId> alive = simulation->entities().alive_entities();
      for (std::size_t index = 0; index < alive.size(); ++index)
      {
        if (alive[index] == context->actor)
        {
          ordinal = static_cast<std::int64_t>(index);
          has_ordinal = true;
          break;
        }
      }
    }
    mix_semantic(*context, "actor", has_ordinal ? std::to_string(ordinal) : "stale",
                 has_payload ? clamp_to_i64(payload.tag) : 0);
    if (has_payload)
      mix_semantic(*context, "actor_payload", "", payload.value);
    if (tracing_enabled())
      trace_host("actor", static_cast<std::int64_t>(context->actor.index()));
    return 1;
  }

  int operation_random(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::rng_draw, "random");
    if (simulation_context == nullptr)
      raise_host_error(L, context, "script.host_unavailable", "Deterministic RNG is unavailable", 0);
    std::int64_t requested = 0;
    read_integer_argument(L, context, 1, "random", requested);
    if (requested < 1 || requested > 1000000000)
    {
      raise_host_error(L, context, "script.invalid_argument",
                       "Host operation 'random' requires a bound between 1 and 1000000000",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    std::uint64_t drawn = 0;
    const core::Status status =
      simulation_context->draw_bounded("campaign", static_cast<std::uint64_t>(requested), drawn);
    if (!status)
      raise_host_error(L, context, first_status_code(status), first_status_message(status),
                       static_cast<std::uint32_t>(current_line(L)));
    lua_pushnumber(L, static_cast<double>(drawn));
    mix_semantic(*context, "random", std::to_string(requested), clamp_to_i64(drawn));
    if (tracing_enabled())
    {
      std::string label = "random:";
      label += std::to_string(requested);
      trace_host(label, clamp_to_i64(drawn));
    }
    return 1;
  }

  int operation_wait(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::wait_request, "wait");
    if (simulation_context == nullptr)
      raise_host_error(L, context, "script.host_unavailable", "Logical wait is unavailable", 0);
    std::int64_t requested = 0;
    read_integer_argument(L, context, 1, "wait", requested);
    const std::uint64_t maximum_wait = std::min<std::uint64_t>(
      limits.max_wait_ticks, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
    if (requested < 0 || static_cast<std::uint64_t>(requested) > maximum_wait)
    {
      raise_host_error(L, context, "script.invalid_wait",
                       "Host wait requires a non-negative integer within the configured tick limit",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    if (requested == 0)
      return 0;
    if (L != context->thread || lua_isyieldable(L) == 0)
    {
      raise_host_error(L, context, "script.invalid_yield", "Host wait must suspend the event entry execution thread",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    const sim::Tick tick = simulation_context->tick_index();
    const std::uint64_t delay = static_cast<std::uint64_t>(requested);
    if (delay > std::numeric_limits<sim::Tick>::max() - tick)
    {
      raise_host_error(L, context, "script.invalid_wait", "Host wait deadline overflows the logical clock",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    context->state = ContextState::waiting;
    context->wait_deadline = tick + delay;
    context->wait_requested = true;
    mix_semantic(*context, "wait", "", static_cast<std::int64_t>(delay));
    if (tracing_enabled())
    {
      std::string label = "wait:";
      label += std::to_string(delay);
      trace_host(label, clamp_to_i64(context->wait_deadline));
      simulation_context->record(sim::TraceEventKind::context_waiting, context->trigger,
                                 clamp_to_i64(context->wait_deadline));
    }
    return lua_yield(L, 0);
  }

  int operation_emit(Context* context, lua_State* L)
  {
    require_capability(L, context, Capability::event_emit, "emit");
    if (simulation_context == nullptr)
      raise_host_error(L, context, "script.host_unavailable", "Nested event emission is unavailable", 0);
    if (lua_type(L, 1) != LUA_TSTRING)
    {
      raise_host_error(L, context, "script.invalid_argument", "Host operation 'emit' requires a trigger string",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    std::size_t length = 0;
    const char* raw = lua_tolstring(L, 1, &length);
    if (raw == nullptr)
      raise_host_error(L, context, "script.invalid_argument", "Missing trigger argument",
                       static_cast<std::uint32_t>(current_line(L)));
    const std::string trigger(raw, length);
    const auto iterator = events.find(trigger);
    if (iterator == events.end())
    {
      raise_host_error(L, context, "event.unknown_trigger", "Unknown event trigger '" + trigger + "'",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    const content::EventDefinition& event = *iterator->second;
    if (static_cast<std::size_t>(context->nesting_depth) + 1u > limits.max_nesting_depth)
    {
      trace_budget("nesting_depth", context->id);
      raise_host_error(L, context, "script.nesting_budget_exhausted", "Nested event invocation depth is exhausted",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    if (contexts.size() >= limits.max_contexts)
      prune_terminal_contexts();
    if (contexts.size() >= limits.max_contexts)
    {
      trace_budget("contexts", context->id);
      raise_host_error(L, context, "script.context_limit_exceeded", "Execution context limit is exhausted",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    bool has_actor = false;
    sim::EntityId actor;
    if (event.context == content::EventContextKind::actor)
    {
      if (!context->has_actor)
      {
        raise_host_error(L, context, "event.actor_required",
                         "Actor-scoped event '" + event.trigger + "' requires an actor-scoped caller",
                         static_cast<std::uint32_t>(current_line(L)));
      }
      if (simulation == nullptr || !simulation->entities().is_alive(context->actor))
      {
        raise_host_error(L, context, "event.invalid_actor", "Caller actor is no longer live",
                         static_cast<std::uint32_t>(current_line(L)));
      }
      has_actor = true;
      actor = context->actor;
    }
    ContextId nested_id = 0;
    try
    {
      queue_context(event, has_actor, actor, context->nesting_depth + 1u, nested_id);
    }
    catch (const std::exception&)
    {
      raise_host_error(L, context, "script.context_limit_exceeded", "Unable to create nested execution context",
                       static_cast<std::uint32_t>(current_line(L)));
    }
    lua_pushnumber(L, static_cast<double>(nested_id));
    mix_semantic(*context, "emit", trigger, clamp_to_i64(nested_id));
    if (tracing_enabled())
    {
      std::string label = "emit:";
      label += trigger;
      trace_host(label, clamp_to_i64(nested_id));
    }
    return 1;
  }
};

void EventRuntime::Impl::interrupt_callback(lua_State* L, int gc)
{
  if (gc >= 0)
    return;
  Impl* impl = static_cast<Impl*>(lua_callbacks(L)->userdata);
  if (impl == nullptr || impl->active == nullptr)
    return;
  Context& context = *impl->active;
  if (!context.abort_code.empty())
    luaL_error(L, "script execution aborted");
  ++context.steps_resume;
  ++context.safepoints_total;
  if (context.steps_resume > static_cast<std::uint64_t>(impl->limits.max_safepoints_per_resume))
  {
    context.abort_code = "script.step_budget_exhausted";
    context.abort_message = "Per-resume Luau safepoint budget is exhausted";
    context.abort_line = 0;
    luaL_error(L, "script step budget exhausted");
  }
  if (context.safepoints_total > static_cast<std::uint64_t>(impl->limits.max_safepoints_total))
  {
    context.abort_code = "script.step_budget_exhausted";
    context.abort_message = "Cumulative Luau safepoint budget is exhausted";
    context.abort_line = 0;
    luaL_error(L, "script step budget exhausted");
  }
}

int EventRuntime::Impl::host_time(lua_State* L)
{
  return guarded(L, &Impl::operation_time);
}

int EventRuntime::Impl::host_counter(lua_State* L)
{
  return guarded(L, &Impl::operation_counter);
}

int EventRuntime::Impl::host_flag(lua_State* L)
{
  return guarded(L, &Impl::operation_flag);
}

int EventRuntime::Impl::host_set_counter(lua_State* L)
{
  return guarded(L, &Impl::operation_set_counter);
}

int EventRuntime::Impl::host_set_flag(lua_State* L)
{
  return guarded(L, &Impl::operation_set_flag);
}

int EventRuntime::Impl::host_actor(lua_State* L)
{
  return guarded(L, &Impl::operation_actor);
}

int EventRuntime::Impl::host_random(lua_State* L)
{
  return guarded(L, &Impl::operation_random);
}

int EventRuntime::Impl::host_wait(lua_State* L)
{
  return guarded(L, &Impl::operation_wait);
}

int EventRuntime::Impl::host_emit(lua_State* L)
{
  return guarded(L, &Impl::operation_emit);
}

int EventRuntime::Impl::host_field_place(lua_State* L)
{
  return guarded(L, &Impl::operation_field_place);
}

int EventRuntime::Impl::host_field_leader(lua_State* L)
{
  return guarded(L, &Impl::operation_field_leader);
}

int EventRuntime::Impl::host_field_object_solid(lua_State* L)
{
  return guarded(L, &Impl::operation_field_object_solid);
}

int EventRuntime::Impl::host_field_object_present(lua_State* L)
{
  return guarded(L, &Impl::operation_field_object_present);
}

int EventRuntime::Impl::host_field_actor_present(lua_State* L)
{
  return guarded(L, &Impl::operation_field_actor_present);
}

int EventRuntime::Impl::host_field_set_object_solid(lua_State* L)
{
  return guarded(L, &Impl::operation_field_set_object_solid);
}

int EventRuntime::Impl::host_presentation_emit(lua_State* L)
{
  return guarded(L, &Impl::operation_presentation_emit);
}

/// @endcond
EventRuntime::EventRuntime(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

EventRuntime::~EventRuntime() = default;

core::Status EventRuntime::create(const content::ResolvedContent& resolved, sim::Simulation& simulation,
                                  const std::vector<content::ScriptSource>& sources,
                                  const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                                  const HostCallbacks& callbacks, std::unique_ptr<EventRuntime>& out)
{
  if (callbacks.read_counter == nullptr || callbacks.read_flag == nullptr || callbacks.write_counter == nullptr ||
      callbacks.write_flag == nullptr || callbacks.actor_info == nullptr)
  {
    return script_error("script.invalid_content", "Host callbacks must all be non-null");
  }
  const bool any_field_callbacks =
    callbacks.field_place != nullptr || callbacks.field_leader != nullptr || callbacks.field_object_solid != nullptr ||
    callbacks.field_object_present != nullptr || callbacks.field_actor_present != nullptr ||
    callbacks.field_set_object_solid != nullptr;
  const bool all_field_callbacks =
    callbacks.field_place != nullptr && callbacks.field_leader != nullptr && callbacks.field_object_solid != nullptr &&
    callbacks.field_object_present != nullptr && callbacks.field_actor_present != nullptr &&
    callbacks.field_set_object_solid != nullptr;
  if (any_field_callbacks && !all_field_callbacks)
    return script_error("script.invalid_content", "Field host callbacks must be complete");
  bool presentation_requested = false;
  for (const content::ResolvedDefinition& resolved_definition : resolved.definitions())
    if (const auto* script = std::get_if<content::ScriptDefinition>(&resolved_definition.definition))
      for (const std::string& token : script->requested_capabilities)
        if (token == "presentation.emit")
          presentation_requested = true;
  if (presentation_requested && callbacks.presentation_emit == nullptr)
    return script_error("script.invalid_content",
                        "Presentation host callback must be non-null when scripts request presentation.emit");
  auto impl = std::make_unique<Impl>();
  impl->resolved = &resolved;
  impl->simulation = &simulation;
  impl->host = callbacks;
  impl->limits = limits;

  std::map<std::string, const content::EventDefinition*> event_defs;
  std::set<content::ContentId> referenced_scripts;
  for (const content::ResolvedDefinition& resolved_definition : resolved.definitions())
  {
    if (const auto* event = std::get_if<content::EventDefinition>(&resolved_definition.definition))
    {
      if (!event_defs.emplace(event->trigger, event).second)
        return script_error("script.invalid_content", "Duplicate event trigger '" + event->trigger + "'");
      referenced_scripts.insert(event->script.target);
    }
  }
  if (referenced_scripts.size() > limits.max_source_files)
    return script_resource("script.source_limit_exceeded",
                           "Referenced script source count exceeds the configured limit");

  std::map<std::string, std::string_view> source_texts;
  for (const content::ScriptSource& source : sources)
    if (!source_texts.emplace(source.path, std::string_view(source.text)).second)
      return script_error("script.invalid_content", "Duplicate script source path '" + source.path + "'");

  std::size_t total_compiled_bytes = 0;
  for (const content::ContentId& script_id : referenced_scripts)
  {
    const content::ContentDefinition* definition = resolved.find(script_id);
    if (definition == nullptr)
      return script_error("script.invalid_content", "Event references missing script definition");
    const auto* script = std::get_if<content::ScriptDefinition>(definition);
    if (script == nullptr)
      return script_error("script.invalid_content", "Event script reference is not a script definition");
    if (script->host_api_version < content::kMinScriptHostApiVersion ||
        script->host_api_version > content::kScriptHostApiVersion)
      return script_error("script.unsupported_host_api", "Script '" + script_id.canonical() +
                                                           "' requires unsupported host API version " +
                                                           std::to_string(script->host_api_version));
    const core::Status source_status = content::validate_script_source_path(script->source);
    if (!source_status)
      return script_error("script.invalid_content", first_status_message(source_status));
    const core::Status entry_status = content::validate_script_entry(script->entry);
    if (!entry_status)
      return script_error("script.invalid_content", first_status_message(entry_status));

    CapabilityMask requested_mask = 0;
    std::set<std::string> seen_tokens;
    for (const std::string& token : script->requested_capabilities)
    {
      const core::Status token_status = content::validate_capability_token(token);
      if (!token_status)
        return script_error("script.unknown_capability", "Script declares an invalid capability token");
      const std::optional<Capability> capability = capability_from_token(token);
      if (!capability.has_value())
        return script_error("script.unknown_capability", "Script declares unknown capability '" + token + "'");
      if (!seen_tokens.insert(token).second)
        return script_error("script.unknown_capability", "Script declares duplicate capability '" + token + "'");
      if (script->host_api_version < 2u &&
          (*capability == Capability::field_read || *capability == Capability::field_write))
        return script_error("script.invalid_content", "Script '" + script_id.canonical() +
                                                        "' requests a field capability below host API version 2");
      if (script->host_api_version < 3u && *capability == Capability::presentation_emit)
        return script_error("script.invalid_content",
                            "Script '" + script_id.canonical() +
                              "' requests a presentation capability below host API version 3");
      if (script->host_api_version < 4u && *capability == Capability::rules_hook)
        return script_error("script.invalid_content", "Script '" + script_id.canonical() +
                                                        "' requests a rules capability below host API version 4");
      requested_mask |= capability_bit(*capability);
    }

    const auto source_iterator = source_texts.find(script->source);
    if (source_iterator == source_texts.end())
      return script_error("script.missing_source",
                          "Source file '" + script->source + "' is missing for script '" + script_id.canonical() + "'");
    const std::string_view source = source_iterator->second;
    if (source.size() > limits.max_source_bytes)
      return script_resource("script.source_limit_exceeded", "Script source exceeds the configured byte limit");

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
      return script_resource("script.compiled_limit_exceeded", "Luau compiler did not return a compiled artifact");
    const std::unique_ptr<char, void (*)(void*)> compiled_guard(raw, &std::free);
    if (compiled_size == 0)
      return script_error("script.compile_failed", "Luau compiler returned an empty artifact");
    if (raw[0] == 0)
    {
      const std::string_view raw_message(raw + 1, compiled_size > 1 ? compiled_size - 1 : 0);
      const std::string message = bounded_excerpt(raw_message, limits.max_diagnostic_length);
      const std::uint32_t line = line_from_message(raw_message);
      (void)line;
      return script_error("script.compile_failed", message.empty() ? "Luau compilation failed" : message);
    }
    if (compiled_size > limits.max_compiled_bytes || total_compiled_bytes > limits.max_compiled_bytes - compiled_size)
      return script_resource("script.compiled_limit_exceeded", "Compiled script artifacts exceed the configured limit");
    total_compiled_bytes += compiled_size;
    Impl::CompiledScript entry;
    entry.script_id = script_id;
    entry.host_api_version = script->host_api_version;
    entry.source_path = script->source;
    entry.entry = script->entry;
    entry.chunkname = script->source;
    entry.requested_mask = requested_mask;
    entry.bytecode.assign(raw, raw + compiled_size);
    impl->compiled.emplace(script_id, std::move(entry));
  }
  impl->events = std::move(event_defs);

  for (const CapabilityGrant& grant : grants)
  {
    if (!grant.script.valid() || grant.script.family().value() != content::kScriptDefinitionFamily)
      return script_error("script.invalid_grant", "Capability grant uses an invalid script identity");
    CapabilityMask mask = 0;
    for (const std::string& token : grant.capabilities)
    {
      const std::optional<Capability> capability = capability_from_token(token);
      if (!capability.has_value())
        return script_error("script.invalid_grant", "Capability grant contains unknown token '" + token + "'");
      mask |= capability_bit(*capability);
    }
    impl->grants[grant.script] |= mask;
  }

  const core::Status vm_status = impl->initialize_vm();
  if (!vm_status)
    return vm_status;
  for (const auto& [id, script] : impl->compiled)
  {
    (void)id;
    const core::Status probe_status = impl->probe_script(script);
    if (!probe_status)
      return probe_status;
  }

  impl->lifetime = std::make_shared<Impl::Lifetime>();
  Impl* raw_impl = impl.get();
  const std::weak_ptr<Impl::Lifetime> weak_lifetime = impl->lifetime;
  const core::Status registration =
    simulation.register_system(sim::SimulationPhase::simulate, "campaign-event-execution",
                               [raw_impl, weak_lifetime](sim::SimulationContext& context)
                               {
                                 if (weak_lifetime.expired())
                                   return core::Status::ok();
                                 return raw_impl->run_tick(context);
                               });
  if (!registration)
    return registration;
  out = std::unique_ptr<EventRuntime>(new EventRuntime(std::move(impl)));
  return core::Status::ok();
}

core::Status EventRuntime::submit(std::string_view trigger, std::optional<sim::EntityId> actor, ContextId& out)
{
  if (impl_->simulation->is_stopped())
    return script_refused("simulation.stopped", "Simulation is stopped");
  if (!impl_->simulation->is_initialized())
    return script_refused("simulation.not_initialized", "Simulation is not initialized");
  return impl_->enqueue_trigger(trigger, actor.has_value(), actor.value_or(sim::EntityId{}), 0, out);
}

core::Status EventRuntime::cancel(ContextId id)
{
  const auto iterator = impl_->contexts.find(id);
  if (iterator == impl_->contexts.end())
    return script_error("event.invalid_context", "Unknown execution context identity");
  Impl::Context& context = *iterator->second;
  if (context.state != ContextState::queued && context.state != ContextState::waiting &&
      context.state != ContextState::running)
    return script_refused("event.context_terminal", "Execution context is already terminal");
  context.state = ContextState::cancelled;
  context.wait_requested = false;
  context.wait_deadline = 0;
  context.diagnostic_code = "event.cancelled";
  context.diagnostic_message = "Execution context was cancelled by the host";
  impl_->release_thread(context);
  impl_->record_context_terminal(context, sim::TraceEventKind::event_cancelled, context.diagnostic_code);
  return core::Status::ok();
}

std::size_t EventRuntime::invalidate_actor(sim::EntityId actor)
{
  std::size_t count = 0;
  for (const auto& [id, context_ptr] : impl_->contexts)
  {
    (void)id;
    Impl::Context& context = *context_ptr;
    if (!context.has_actor || !(context.actor == actor))
      continue;
    if (context.state != ContextState::queued && context.state != ContextState::waiting &&
        context.state != ContextState::running)
      continue;
    impl_->invalidate_context(context, "actor.invalidated", "Actor subject was destroyed");
    ++count;
  }
  return count;
}

std::size_t EventRuntime::invalidate_all(std::string_view code, std::string_view message)
{
  std::size_t count = 0;
  for (const auto& [id, context_ptr] : impl_->contexts)
  {
    (void)id;
    Impl::Context& context = *context_ptr;
    if (context.state != ContextState::queued && context.state != ContextState::waiting &&
        context.state != ContextState::running)
      continue;
    impl_->invalidate_context(context, std::string(code), std::string(message));
    ++count;
  }
  return count;
}

std::vector<EventContextInfo> EventRuntime::contexts() const
{
  std::vector<EventContextInfo> result;
  result.reserve(impl_->contexts.size());
  for (const auto& [id, context_ptr] : impl_->contexts)
    result.push_back(Impl::context_info(id, *context_ptr));
  return result;
}

std::optional<EventContextInfo> EventRuntime::context(ContextId id) const
{
  const auto iterator = impl_->contexts.find(id);
  if (iterator == impl_->contexts.end())
    return std::nullopt;
  return Impl::context_info(id, *iterator->second);
}

void EventRuntime::append_semantic_text(std::string& out) const
{
  out += "ct-execution-v1\n";
  out += "next_context_id=";
  out += std::to_string(impl_->next_context_id);
  out += '\n';
  for (const auto& [id, context_ptr] : impl_->contexts)
  {
    (void)id;
    impl_->append_context_text(out, *context_ptr);
  }
}

const ExecutionLimits& EventRuntime::limits() const noexcept
{
  return impl_->limits;
}

std::size_t EventRuntime::compiled_script_count() const noexcept
{
  return impl_->compiled.size();
}

std::size_t EventRuntime::vm_memory_bytes() const noexcept
{
  return impl_->alloc.bytes;
}

std::size_t EventRuntime::vm_peak_memory_bytes() const noexcept
{
  return impl_->alloc.peak;
}

} // namespace ct::scripting
