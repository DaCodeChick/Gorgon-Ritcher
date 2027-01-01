#include <ct/core/ascii.hpp>
#include <ct/scripting/rule_runtime.hpp>

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#if defined(LUA_USE_LONGJMP) && LUA_USE_LONGJMP
#  error "ct::scripting requires a Luau VM built with C++ exception error handling"
#endif

#include <algorithm>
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
#include <string>
#include <string_view>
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

core::Status hook_error(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

core::Status hook_resource(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, std::move(code), std::move(message));
}

std::string bounded_excerpt(std::string_view text, std::size_t limit)
{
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

enum class AbortReason : std::uint8_t
{
  none,
  per_call_safepoints,
  total_safepoints,
  hook_calls,
};

struct ValueGuard final
{
  lua_State* vm{nullptr};
  explicit ValueGuard(lua_State* state) : vm(state) {}
  ~ValueGuard() { lua_settop(vm, 0); }
};
} // namespace

/// @cond INTERNAL
struct RuleRuntime::Impl final
{
  const content::ResolvedContent* resolved{nullptr};
  content::ContentId script_id{};
  RuleHookLimits limits{};
  AllocState alloc{};
  lua_State* vm{nullptr};
  lua_State* thread{nullptr};
  int thread_ref{LUA_NOREF};
  std::size_t compiled_bytes{0};
  CapabilityMask capabilities{0};
  std::uint64_t invocations{0};
  std::uint64_t safepoints_total{0};
  std::uint64_t steps_current{0};
  std::uint64_t max_steps_per_call{0};
  std::uint64_t max_total_safepoints{0};
  AbortReason abort_reason{AbortReason::none};
  content::ScriptDefinition script{};

  static void interrupt_callback(lua_State* L, int gc)
  {
    (void)gc;
    Impl* impl = static_cast<Impl*>(lua_callbacks(L)->userdata);
    if (impl == nullptr)
      return;
    ++impl->steps_current;
    ++impl->safepoints_total;
    if (impl->steps_current > impl->max_steps_per_call)
    {
      impl->abort_reason = AbortReason::per_call_safepoints;
      luaL_error(L, "rule hook safepoint budget exhausted");
    }
    if (impl->safepoints_total > impl->max_total_safepoints)
    {
      impl->abort_reason = AbortReason::total_safepoints;
      luaL_error(L, "rule hook total safepoint budget exhausted");
    }
  }

  void remove_global(const char* name)
  {
    lua_pushnil(vm);
    lua_setfield(vm, LUA_GLOBALSINDEX, name);
  }

  core::Status initialize_vm()
  {
    vm = lua_newstate(&tracked_alloc, &alloc);
    if (vm == nullptr)
      return hook_resource("script.memory_budget_exhausted", "Unable to allocate the rule-hook VM");
    try
    {
      luaL_openlibs(vm);
      for (const char* name : {"os", "debug", "print", "gcinfo", "getfenv", "setfenv", "newproxy", "load", "loadstring",
                               "dofile", "loadfile", "require", "collectgarbage", "module"})
        remove_global(name);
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
      alloc.limit = limits.execution.max_memory_bytes;
      alloc.limit_enabled = true;
      if (alloc.bytes > alloc.limit)
        return hook_resource("script.memory_budget_exhausted", "Rule-hook VM initialization exceeds the memory budget");
    }
    catch (const std::exception&)
    {
      return hook_error("script.vm_init_failed", "Luau VM initialization failed");
    }
    return core::Status::ok();
  }

  core::Status load_script(const content::ScriptDefinition& script_value,
                           const std::vector<content::ScriptSource>& sources)
  {
    const auto source_iterator = std::find_if(sources.begin(), sources.end(), [&](const content::ScriptSource& source)
                                              { return source.path == script_value.source; });
    if (source_iterator == sources.end())
      return hook_error("script.missing_source", "Source file '" + script_value.source + "' is missing for script '" +
                                                   script_id.canonical() + "'");
    if (source_iterator->text.size() > limits.execution.max_source_bytes)
      return hook_resource("script.source_limit_exceeded", "Script source exceeds the configured byte limit");
    lua_CompileOptions options{};
    options.optimizationLevel = 1;
    options.debugLevel = 1;
    std::size_t compiled_size = 0;
    char* raw = nullptr;
    try
    {
      raw = luau_compile(source_iterator->text.data(), source_iterator->text.size(), &options, &compiled_size);
    }
    catch (const std::exception&)
    {
      raw = nullptr;
    }
    if (raw == nullptr)
      return hook_resource("script.compiled_limit_exceeded", "Luau compiler did not return an artifact");
    const std::unique_ptr<char, void (*)(void*)> guard(raw, &std::free);
    if (compiled_size == 0)
      return hook_error("script.compile_failed", "Luau compiler returned an empty artifact");
    if (raw[0] == 0)
    {
      const std::string_view message(raw + 1, compiled_size > 1 ? compiled_size - 1 : 0);
      return hook_error("script.compile_failed", bounded_excerpt(message, limits.execution.max_diagnostic_length));
    }
    if (compiled_size > limits.execution.max_compiled_bytes)
      return hook_resource("script.compiled_limit_exceeded", "Compiled script artifact exceeds the configured limit");
    compiled_bytes = compiled_size;
    try
    {
      thread = lua_newthread(vm);
      if (thread == nullptr)
        return hook_resource("script.memory_budget_exhausted", "Unable to allocate the rule-hook thread");
      thread_ref = lua_ref(vm, -1);
      luaL_sandboxthread(thread);
      steps_current = 0;
      abort_reason = AbortReason::none;
      if (luau_load(thread, script_value.source.c_str(), raw, compiled_size, 0) != 0)
        return hook_error("script.load_failed", "Luau bytecode loading failed");
      if (lua_pcall(thread, 0, 0, 0) != 0)
      {
        if (alloc.limit_hit)
          return hook_resource("script.memory_budget_exhausted", "Luau memory budget exhausted during module load");
        const char* text = lua_tostring(thread, -1);
        return hook_error("script.load_failed", text == nullptr
                                                  ? "Luau module execution failed"
                                                  : bounded_excerpt(text, limits.execution.max_diagnostic_length));
      }
      lua_settop(thread, 0);
    }
    catch (const std::exception&)
    {
      if (alloc.limit_hit)
        return hook_resource("script.memory_budget_exhausted", "Luau memory budget exhausted during module load");
      return hook_error("script.load_failed", "Luau module loading failed");
    }
    return core::Status::ok();
  }

  bool has_function(std::string_view function) const noexcept
  {
    if (thread == nullptr || function.empty())
      return false;
    const std::string name(function);
    lua_getfield(thread, LUA_GLOBALSINDEX, name.c_str());
    const bool result = lua_isfunction(thread, -1) != 0;
    lua_pop(thread, 1);
    return result;
  }
};
/// @endcond

RuleHookValue RuleHookValue::from_integer(std::int64_t value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::integer;
  out.integer = value;
  return out;
}

RuleHookValue RuleHookValue::from_boolean(bool value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::boolean;
  out.boolean = value;
  return out;
}

RuleHookValue RuleHookValue::from_string(std::string value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::string;
  out.text = std::move(value);
  return out;
}

RuleHookValue RuleHookValue::from_integers(std::vector<std::int64_t> value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::integers;
  out.integers = std::move(value);
  return out;
}

RuleRuntime::~RuleRuntime()
{
  reset();
}

RuleRuntime::RuleRuntime(RuleRuntime&&) noexcept = default;
RuleRuntime& RuleRuntime::operator=(RuleRuntime&&) noexcept = default;

void RuleRuntime::reset() noexcept
{
  if (impl_ == nullptr)
    return;
  if (impl_->vm != nullptr && impl_->thread_ref > LUA_REFNIL)
  {
    try
    {
      lua_unref(impl_->vm, impl_->thread_ref);
    }
    catch (const std::exception&)
    {
    }
  }
  if (impl_->vm != nullptr)
  {
    try
    {
      lua_close(impl_->vm);
    }
    catch (const std::exception&)
    {
    }
  }
  impl_.reset();
}

core::Status RuleRuntime::create(const content::ResolvedContent& resolved, const content::ContentId& script_id,
                                 const std::vector<content::ScriptSource>& sources,
                                 const std::vector<CapabilityGrant>& grants, const RuleHookLimits& limits,
                                 std::unique_ptr<RuleRuntime>& out)
{
  out.reset();
  if (script_id.family().value() != content::kScriptDefinitionFamily)
    return hook_error("script.invalid_content", "Rule runtime requires a script.luau identity");
  const content::ContentDefinition* definition = resolved.find(script_id);
  if (definition == nullptr)
    return hook_error("script.invalid_content", "Rule script definition was not found in resolved content");
  auto runtime = std::unique_ptr<RuleRuntime>(new RuleRuntime());
  runtime->impl_ = std::make_unique<Impl>();
  Impl& impl = *runtime->impl_;
  impl.resolved = &resolved;
  impl.limits = limits;
  impl.max_steps_per_call = limits.execution.max_safepoints_per_resume;
  impl.max_total_safepoints = limits.execution.max_safepoints_total;

  const auto* script_def = std::get_if<content::ScriptDefinition>(definition);
  if (script_def == nullptr)
    return hook_error("script.invalid_content", "Rule profile script reference is not a script definition");
  std::set<std::string> requested_tokens;
  CapabilityMask requested_mask = 0;
  for (const std::string& token : script_def->requested_capabilities)
  {
    const std::optional<Capability> capability = capability_from_token(token);
    if (!capability.has_value())
      return hook_error("script.unknown_capability", "Script declares unknown capability '" + token + "'");
    if (!requested_tokens.insert(token).second)
      return hook_error("script.unknown_capability", "Script declares duplicate capability '" + token + "'");
    if (*capability == Capability::rules_hook && script_def->host_api_version < 4u)
      return hook_error("script.invalid_content", "rules.hook requires host API version 4");
    requested_mask |= capability_bit(*capability);
  }
  if ((requested_mask & capability_bit(Capability::rules_hook)) == 0)
    return hook_error("script.missing_capability", "Rule script must request capability 'rules.hook'");

  CapabilityMask grant_mask = 0;
  for (const CapabilityGrant& grant : grants)
  {
    if (!grant.script.valid() || grant.script.family().value() != content::kScriptDefinitionFamily)
      return hook_error("script.invalid_grant", "Capability grant uses an invalid script identity");
    CapabilityMask mask = 0;
    for (const std::string& token : grant.capabilities)
    {
      const std::optional<Capability> capability = capability_from_token(token);
      if (!capability.has_value())
        return hook_error("script.invalid_grant", "Capability grant contains unknown token '" + token + "'");
      mask |= capability_bit(*capability);
    }
    if (grant.script == script_id)
      grant_mask |= mask;
  }
  impl.capabilities = requested_mask & grant_mask;
  if ((impl.capabilities & capability_bit(Capability::rules_hook)) == 0)
    return hook_error("script.missing_capability", "Trusted policy did not grant capability 'rules.hook'");

  const core::Status validation_status = [&]() -> core::Status
  {
    if (script_def->host_api_version < content::kMinScriptHostApiVersion ||
        script_def->host_api_version > content::kScriptHostApiVersion)
      return hook_error("script.unsupported_host_api", "Script requires an unsupported host API version");
    if (script_def->host_api_version < 4u)
      return hook_error("script.unsupported_host_api", "Rule hooks require host API version 4");
    if (!content::validate_script_source_path(script_def->source))
      return hook_error("script.invalid_content", "Script source path is invalid");
    if (!content::validate_script_entry(script_def->entry))
      return hook_error("script.invalid_content", "Script entry is invalid");
    return core::Status::ok();
  }();
  if (!validation_status)
    return validation_status;
  impl.script = *script_def;
  impl.script_id = script_id;
  const core::Status vm_status = impl.initialize_vm();
  if (!vm_status)
    return vm_status;
  const core::Status compile_status = impl.load_script(*script_def, sources);
  if (!compile_status)
    return compile_status;
  if (!impl.has_function(script_def->entry))
    return hook_error("script.invalid_entry", "Entry function '" + script_def->entry + "' is not defined by script '" +
                                                script_id.canonical() + "'");
  out = std::move(runtime);
  return core::Status::ok();
}

bool RuleRuntime::has_function(std::string_view function) const noexcept
{
  return impl_ != nullptr && impl_->has_function(function);
}

core::Status RuleRuntime::invoke(std::string_view function, const RuleHookInput& input, RuleHookValue& out)
{
  if (impl_ == nullptr || impl_->thread == nullptr)
    return hook_error("script.vm_unavailable", "Rule runtime is not initialized");
  Impl& impl = *impl_;
  if (function.empty() || function.size() > 64)
    return hook_error("script.invalid_hook", "Hook function name is invalid");
  for (const char character : function)
    if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_'))
      return hook_error("script.invalid_hook", "Hook function name must be a lowercase identifier");
  if (input.size() > impl.limits.max_input_fields)
    return hook_resource("script.hook_input_limit_exceeded", "Hook input field count exceeds the configured limit");
  std::set<std::string> names;
  for (const RuleHookField& field : input)
  {
    if (field.name.empty() || field.name.size() > 64 || !names.insert(field.name).second)
      return hook_error("script.invalid_hook_input", "Hook input fields must have unique bounded names");
    if (field.value.kind == RuleHookValueKind::string && field.value.text.size() > impl.limits.max_string_bytes)
      return hook_resource("script.hook_input_limit_exceeded", "Hook input string exceeds the bounded length");
    if (field.value.kind == RuleHookValueKind::integers && field.value.integers.size() > impl.limits.max_integers)
      return hook_resource("script.hook_input_limit_exceeded", "Hook input integer list exceeds the bounded length");
    if (field.value.kind == RuleHookValueKind::integer)
    {
      const std::uint64_t magnitude = field.value.integer < 0
                                        ? static_cast<std::uint64_t>(-(field.value.integer + 1)) + 1u
                                        : static_cast<std::uint64_t>(field.value.integer);
      if (magnitude > (std::uint64_t{1} << 53u))
        return hook_error("script.invalid_hook_input", "Hook integer input is outside exact Luau integer range");
    }
  }
  if (impl.invocations >= impl.limits.max_hook_calls)
    return hook_resource("script.hook_call_budget_exhausted", "Rule hook call budget is exhausted");
  if (!impl.has_function(function))
    return hook_error("script.function_missing", "Hook function '" + std::string(function) + "' is not defined");
  const int base_top = lua_gettop(impl.vm);
  impl.steps_current = 0;
  impl.abort_reason = AbortReason::none;
  impl.alloc.limit_hit = false;
  out = RuleHookValue{};
  try
  {
    lua_State* L = impl.thread;
    lua_settop(L, 0);
    if (lua_checkstack(L, 4) == 0)
      return hook_resource("script.memory_budget_exhausted", "Unable to grow the Luau stack");
    lua_newtable(L);
    for (const RuleHookField& field : input)
    {
      switch (field.value.kind)
      {
        case RuleHookValueKind::integer:
          lua_pushnumber(L, static_cast<double>(field.value.integer));
          break;
        case RuleHookValueKind::boolean:
          lua_pushboolean(L, field.value.boolean ? 1 : 0);
          break;
        case RuleHookValueKind::string:
          lua_pushlstring(L, field.value.text.data(), field.value.text.size());
          break;
        case RuleHookValueKind::integers:
        {
          lua_newtable(L);
          for (std::size_t index = 0; index < field.value.integers.size(); ++index)
          {
            lua_pushnumber(L, static_cast<double>(field.value.integers[index]));
            lua_rawseti(L, -2, static_cast<int>(index + 1u));
          }
          break;
        }
      }
      lua_setfield(L, -2, field.name.c_str());
    }
    lua_setreadonly(L, -1, 1);
    const std::string name(function);
    lua_getfield(L, LUA_GLOBALSINDEX, name.c_str());
    lua_pushvalue(L, 1);
    ++impl.invocations;
    if (lua_pcall(L, 1, 1, 0) != 0)
    {
      const char* message = lua_tostring(L, -1);
      const std::string excerpt = message == nullptr
                                    ? std::string("Rule hook execution failed")
                                    : bounded_excerpt(message, impl.limits.execution.max_diagnostic_length);
      lua_settop(L, 0);
      if (impl.abort_reason == AbortReason::per_call_safepoints)
        return hook_resource("script.execution_budget_exhausted", "Rule hook per-call safepoint budget is exhausted");
      if (impl.abort_reason == AbortReason::total_safepoints)
        return hook_resource("script.safepoint_total_exhausted", "Rule hook total safepoint budget is exhausted");
      if (impl.alloc.limit_hit)
        return hook_resource("script.memory_budget_exhausted", "Rule-hook VM memory budget is exhausted");
      return hook_error("script.hook_failed", excerpt);
    }
    const int type = lua_type(L, -1);
    if (type == LUA_TNUMBER)
    {
      const double number = lua_tonumber(L, -1);
      if (!std::isfinite(number) || std::floor(number) != number || number < -9007199254740992.0 ||
          number > 9007199254740992.0)
        return hook_error("script.invalid_hook_output", "Hook numeric output must be an exact signed integer");
      out = RuleHookValue::from_integer(static_cast<std::int64_t>(number));
    }
    else if (type == LUA_TBOOLEAN)
    {
      out = RuleHookValue::from_boolean(lua_toboolean(L, -1) != 0);
    }
    else if (type == LUA_TSTRING)
    {
      std::size_t length = 0;
      const char* text = lua_tolstring(L, -1, &length);
      if (text == nullptr)
        return hook_error("script.invalid_hook_output", "Hook string output is unavailable");
      if (length > impl.limits.max_string_bytes)
        return hook_resource("script.hook_output_limit_exceeded", "Hook string output exceeds the bounded length");
      out = RuleHookValue::from_string(std::string(text, length));
    }
    else if (type == LUA_TTABLE)
    {
      const int length = static_cast<int>(lua_objlen(L, -1));
      if (length < 0 || static_cast<std::size_t>(length) > impl.limits.max_integers)
        return hook_resource("script.hook_output_limit_exceeded",
                             "Hook integer-list output exceeds the bounded length");
      std::vector<std::int64_t> values;
      values.reserve(static_cast<std::size_t>(length));
      std::size_t entries = 0;
      lua_pushnil(L);
      while (lua_next(L, -2) != 0)
      {
        ++entries;
        lua_pop(L, 1);
        if (entries > static_cast<std::size_t>(length))
        {
          lua_settop(L, 0);
          return hook_error("script.invalid_hook_output", "Hook table output must be a dense integer array");
        }
      }
      for (int index = 1; index <= length; ++index)
      {
        lua_rawgeti(L, -1, index);
        if (lua_type(L, -1) != LUA_TNUMBER)
        {
          lua_settop(L, 0);
          return hook_error("script.invalid_hook_output", "Hook table output must be a dense integer array");
        }
        const double number = lua_tonumber(L, -1);
        lua_pop(L, 1);
        if (!std::isfinite(number) || std::floor(number) != number || number < -9007199254740992.0 ||
            number > 9007199254740992.0)
        {
          lua_settop(L, 0);
          return hook_error("script.invalid_hook_output", "Hook table elements must be exact signed integers");
        }
        values.push_back(static_cast<std::int64_t>(number));
      }
      out = RuleHookValue::from_integers(std::move(values));
    }
    else
    {
      lua_settop(L, 0);
      return hook_error("script.invalid_hook_output", "Hook '" + std::string(function) + "' output type " +
                                                        std::to_string(type) +
                                                        " is not integer, boolean, string or integer list");
    }
    lua_settop(L, 0);
  }
  catch (const std::exception&)
  {
    lua_settop(impl.vm, base_top);
    if (impl.alloc.limit_hit)
      return hook_resource("script.memory_budget_exhausted", "Rule-hook VM memory budget is exhausted");
    return hook_error("script.hook_failed", "Rule hook execution failed");
  }
  lua_settop(impl.vm, base_top);
  return core::Status::ok();
}

RuleHookStats RuleRuntime::stats() const noexcept
{
  if (impl_ == nullptr)
    return {};
  RuleHookStats stats;
  stats.invocations = impl_->invocations;
  stats.safepoints_total = impl_->safepoints_total;
  stats.vm_memory_bytes = impl_->alloc.bytes;
  stats.vm_peak_memory_bytes = impl_->alloc.peak;
  stats.compiled_bytes = impl_->compiled_bytes;
  stats.capabilities = impl_->capabilities;
  return stats;
}

const content::ContentId& RuleRuntime::script_id() const noexcept
{
  static const content::ContentId empty{};
  return impl_ == nullptr ? empty : impl_->script_id;
}

const RuleHookLimits& RuleRuntime::limits() const noexcept
{
  static const RuleHookLimits defaults{};
  return impl_ == nullptr ? defaults : impl_->limits;
}

} // namespace ct::scripting
