#include "luau_infrastructure.hpp"

#include <ct/scripting/rule_runtime.hpp>

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#if defined(LUA_USE_LONGJMP) && LUA_USE_LONGJMP
#  error "CT::Scripting requires a Luau VM built with C++ exception error handling"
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

namespace CT::Scripting
{
namespace
{
using Detail::CompileLuauSource;
using Detail::CreateSandboxedLuauVM;
using Detail::LuauBoundedExcerpt;
using Detail::LuauResourceError;
using Detail::LuauValidationError;

enum class AbortReason : std::uint8_t
{
  None,
  PerCallSafepoints,
  TotalSafepoints,
  HookCalls,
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
  const Content::ResolvedContent* resolved{nullptr};
  Content::ContentID scriptID{};
  RuleHookLimits limits{};
  Detail::LuauAllocState alloc{};
  lua_State* vm{nullptr};
  lua_State* thread{nullptr};
  int threadRef{LUA_NOREF};
  std::size_t compiledBytes{0};
  CapabilityMask capabilities{0};
  std::uint64_t invocations{0};
  std::uint64_t safepointsTotal{0};
  std::uint64_t stepsCurrent{0};
  std::uint64_t maxStepsPerCall{0};
  std::uint64_t maxTotalSafepoints{0};
  AbortReason abortReason{AbortReason::None};
  Content::ScriptDefinition script{};

  static void InterruptCallback(lua_State* l, int gc)
  {
    (void)gc;
    Impl* impl = static_cast<Impl*>(lua_callbacks(l)->userdata);
    if (impl == nullptr)
      return;
    ++impl->stepsCurrent;
    ++impl->safepointsTotal;
    if (impl->stepsCurrent > impl->maxStepsPerCall)
    {
      impl->abortReason = AbortReason::PerCallSafepoints;
      luaL_error(l, "rule hook safepoint budget exhausted");
    }
    if (impl->safepointsTotal > impl->maxTotalSafepoints)
    {
      impl->abortReason = AbortReason::TotalSafepoints;
      luaL_error(l, "rule hook total safepoint budget exhausted");
    }
  }

  void RemoveGlobal(const char* name)
  {
    lua_pushnil(vm);
    lua_setfield(vm, LUA_GLOBALSINDEX, name);
  }

  Core::Status InitializeVM()
  {
    return CreateSandboxedLuauVM(
      alloc, Detail::LuauVMSetup{limits.execution.maxMemoryBytes, this, &Impl::InterruptCallback}, vm);
  }

  Core::Status LoadScript(const Content::ScriptDefinition& scriptValue,
                          const std::vector<Content::ScriptSource>& sources)
  {
    const auto sourceIterator = std::find_if(sources.begin(), sources.end(), [&](const Content::ScriptSource& source)
                                             { return source.path == scriptValue.source; });
    if (sourceIterator == sources.end())
      return LuauValidationError("script.missing_source", "Source file '" + scriptValue.source +
                                                            "' is missing for script '" + scriptID.Canonical() + "'");
    std::vector<char> bytecode;
    if (Core::Status status = CompileLuauSource(sourceIterator->text, limits.execution, bytecode); !status)
      return status;
    compiledBytes = bytecode.size();
    try
    {
      thread = lua_newthread(vm);
      if (thread == nullptr)
        return LuauResourceError("script.memory_budget_exhausted", "Unable to allocate the rule-hook thread");
      threadRef = lua_ref(vm, -1);
      luaL_sandboxthread(thread);
      stepsCurrent = 0;
      abortReason = AbortReason::None;
      if (luau_load(thread, scriptValue.source.c_str(), bytecode.data(), bytecode.size(), 0) != 0)
        return LuauValidationError("script.load_failed", "Luau bytecode loading failed");
      if (lua_pcall(thread, 0, 0, 0) != 0)
      {
        if (alloc.limitHit)
          return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget exhausted during module load");
        const char* text = lua_tostring(thread, -1);
        return LuauValidationError("script.load_failed",
                                   text == nullptr ? "Luau module execution failed"
                                                   : LuauBoundedExcerpt(text, limits.execution.maxDiagnosticLength));
      }
      lua_settop(thread, 0);
    }
    catch (const std::exception&)
    {
      if (alloc.limitHit)
        return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget exhausted during module load");
      return LuauValidationError("script.load_failed", "Luau module loading failed");
    }
    return Core::Status::Ok();
  }

  bool HasFunction(std::string_view function) const noexcept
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

RuleHookValue RuleHookValue::FromInteger(std::int64_t value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::Integer;
  out.integer = value;
  return out;
}

RuleHookValue RuleHookValue::FromBoolean(bool value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::Boolean;
  out.boolean = value;
  return out;
}

RuleHookValue RuleHookValue::FromString(std::string value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::String;
  out.text = std::move(value);
  return out;
}

RuleHookValue RuleHookValue::FromIntegers(std::vector<std::int64_t> value)
{
  RuleHookValue out;
  out.kind = RuleHookValueKind::Integers;
  out.integers = std::move(value);
  return out;
}

RuleRuntime::~RuleRuntime()
{
  Reset();
}

RuleRuntime::RuleRuntime(RuleRuntime&&) noexcept = default;
RuleRuntime& RuleRuntime::operator=(RuleRuntime&&) noexcept = default;

void RuleRuntime::Reset() noexcept
{
  if (impl_ == nullptr)
    return;
  if (impl_->vm != nullptr && impl_->threadRef > LUA_REFNIL)
  {
    try
    {
      lua_unref(impl_->vm, impl_->threadRef);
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

Core::Status RuleRuntime::Create(const Content::ResolvedContent& resolved, const Content::ContentID& scriptID,
                                 const std::vector<Content::ScriptSource>& sources,
                                 const std::vector<CapabilityGrant>& grants, const RuleHookLimits& limits,
                                 std::unique_ptr<RuleRuntime>& out)
{
  out.reset();
  if (scriptID.Family().Value() != Content::ScriptDefinitionFamily)
    return LuauValidationError("script.invalid_content", "Rule runtime requires a script.luau identity");
  const Content::ContentDefinition* definition = resolved.Find(scriptID);
  if (definition == nullptr)
    return LuauValidationError("script.invalid_content", "Rule script definition was not found in resolved content");
  auto runtime = std::unique_ptr<RuleRuntime>(new RuleRuntime());
  runtime->impl_ = std::make_unique<Impl>();
  Impl& impl = *runtime->impl_;
  impl.resolved = &resolved;
  impl.limits = limits;
  impl.maxStepsPerCall = limits.execution.maxSafepointsPerResume;
  impl.maxTotalSafepoints = limits.execution.maxSafepointsTotal;

  const auto* scriptDef = std::get_if<Content::ScriptDefinition>(definition);
  if (scriptDef == nullptr)
    return LuauValidationError("script.invalid_content", "Rule profile script reference is not a script definition");
  std::set<std::string> requestedTokens;
  CapabilityMask requestedMask = 0;
  for (const std::string& token : scriptDef->requestedCapabilities)
  {
    const std::optional<Capability> capability = CapabilityFromToken(token);
    if (!capability.has_value())
      return LuauValidationError("script.unknown_capability", "Script declares unknown capability '" + token + "'");
    if (!requestedTokens.insert(token).second)
      return LuauValidationError("script.unknown_capability", "Script declares duplicate capability '" + token + "'");
    if (*capability == Capability::RulesHook && scriptDef->hostAPIVersion < 4u)
      return LuauValidationError("script.invalid_content", "rules.hook requires host API version 4");
    requestedMask |= CapabilityBit(*capability);
  }
  if ((requestedMask & CapabilityBit(Capability::RulesHook)) == 0)
    return LuauValidationError("script.missing_capability", "Rule script must request capability 'rules.hook'");

  CapabilityMask grantMask = 0;
  for (const CapabilityGrant& grant : grants)
  {
    if (!grant.script.Valid() || grant.script.Family().Value() != Content::ScriptDefinitionFamily)
      return LuauValidationError("script.invalid_grant", "Capability grant uses an invalid script identity");
    CapabilityMask mask = 0;
    for (const std::string& token : grant.capabilities)
    {
      const std::optional<Capability> capability = CapabilityFromToken(token);
      if (!capability.has_value())
        return LuauValidationError("script.invalid_grant", "Capability grant contains unknown token '" + token + "'");
      mask |= CapabilityBit(*capability);
    }
    if (grant.script == scriptID)
      grantMask |= mask;
  }
  impl.capabilities = requestedMask & grantMask;
  if ((impl.capabilities & CapabilityBit(Capability::RulesHook)) == 0)
    return LuauValidationError("script.missing_capability", "Trusted policy did not grant capability 'rules.hook'");

  const Core::Status validationStatus = [&]() -> Core::Status
  {
    if (scriptDef->hostAPIVersion < Content::MinScriptHostAPIVersion ||
        scriptDef->hostAPIVersion > Content::ScriptHostAPIVersion)
      return LuauValidationError("script.unsupported_host_api", "Script requires an unsupported host API version");
    if (scriptDef->hostAPIVersion < 4u)
      return LuauValidationError("script.unsupported_host_api", "Rule hooks require host API version 4");
    if (!Content::ValidateScriptSourcePath(scriptDef->source))
      return LuauValidationError("script.invalid_content", "Script source path is invalid");
    if (!Content::ValidateScriptEntry(scriptDef->entry))
      return LuauValidationError("script.invalid_content", "Script entry is invalid");
    return Core::Status::Ok();
  }();
  if (!validationStatus)
    return validationStatus;
  impl.script = *scriptDef;
  impl.scriptID = scriptID;
  const Core::Status vmStatus = impl.InitializeVM();
  if (!vmStatus)
    return vmStatus;
  const Core::Status compileStatus = impl.LoadScript(*scriptDef, sources);
  if (!compileStatus)
    return compileStatus;
  if (!impl.HasFunction(scriptDef->entry))
    return LuauValidationError("script.invalid_entry", "Entry function '" + scriptDef->entry +
                                                         "' is not defined by script '" + scriptID.Canonical() + "'");
  out = std::move(runtime);
  return Core::Status::Ok();
}

bool RuleRuntime::HasFunction(std::string_view function) const noexcept
{
  return impl_ != nullptr && impl_->HasFunction(function);
}

Core::Status RuleRuntime::Invoke(std::string_view function, const RuleHookInput& input, RuleHookValue& out)
{
  if (impl_ == nullptr || impl_->thread == nullptr)
    return LuauValidationError("script.vm_unavailable", "Rule runtime is not initialized");
  Impl& impl = *impl_;
  if (function.empty() || function.size() > 64)
    return LuauValidationError("script.invalid_hook", "Hook function name is invalid");
  for (const char character : function)
    if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_'))
      return LuauValidationError("script.invalid_hook", "Hook function name must be a lowercase identifier");
  if (input.size() > impl.limits.maxInputFields)
    return LuauResourceError("script.hook_input_limit_exceeded", "Hook input field count exceeds the configured limit");
  std::set<std::string> names;
  for (const RuleHookField& field : input)
  {
    if (field.name.empty() || field.name.size() > 64 || !names.insert(field.name).second)
      return LuauValidationError("script.invalid_hook_input", "Hook input fields must have unique bounded names");
    if (field.value.kind == RuleHookValueKind::String && field.value.text.size() > impl.limits.maxStringBytes)
      return LuauResourceError("script.hook_input_limit_exceeded", "Hook input string exceeds the bounded length");
    if (field.value.kind == RuleHookValueKind::Integers && field.value.integers.size() > impl.limits.maxIntegers)
      return LuauResourceError("script.hook_input_limit_exceeded",
                               "Hook input integer list exceeds the bounded length");
    if (field.value.kind == RuleHookValueKind::Integer)
    {
      const std::uint64_t magnitude = field.value.integer < 0
                                        ? static_cast<std::uint64_t>(-(field.value.integer + 1)) + 1u
                                        : static_cast<std::uint64_t>(field.value.integer);
      if (magnitude > (std::uint64_t{1} << 53u))
        return LuauValidationError("script.invalid_hook_input",
                                   "Hook integer input is outside exact Luau integer range");
    }
  }
  if (impl.invocations >= impl.limits.maxHookCalls)
    return LuauResourceError("script.hook_call_budget_exhausted", "Rule hook call budget is exhausted");
  if (!impl.HasFunction(function))
    return LuauValidationError("script.function_missing",
                               "Hook function '" + std::string(function) + "' is not defined");
  const int baseTop = lua_gettop(impl.vm);
  impl.stepsCurrent = 0;
  impl.abortReason = AbortReason::None;
  impl.alloc.limitHit = false;
  out = RuleHookValue{};
  try
  {
    lua_State* l = impl.thread;
    lua_settop(l, 0);
    if (lua_checkstack(l, 4) == 0)
      return LuauResourceError("script.memory_budget_exhausted", "Unable to grow the Luau stack");
    lua_newtable(l);
    for (const RuleHookField& field : input)
    {
      switch (field.value.kind)
      {
        case RuleHookValueKind::Integer:
          lua_pushnumber(l, static_cast<double>(field.value.integer));
          break;
        case RuleHookValueKind::Boolean:
          lua_pushboolean(l, field.value.boolean ? 1 : 0);
          break;
        case RuleHookValueKind::String:
          lua_pushlstring(l, field.value.text.data(), field.value.text.size());
          break;
        case RuleHookValueKind::Integers:
        {
          lua_newtable(l);
          for (std::size_t index = 0; index < field.value.integers.size(); ++index)
          {
            lua_pushnumber(l, static_cast<double>(field.value.integers[index]));
            lua_rawseti(l, -2, static_cast<int>(index + 1u));
          }
          break;
        }
      }
      lua_setfield(l, -2, field.name.c_str());
    }
    lua_setreadonly(l, -1, 1);
    const std::string name(function);
    lua_getfield(l, LUA_GLOBALSINDEX, name.c_str());
    lua_pushvalue(l, 1);
    ++impl.invocations;
    if (lua_pcall(l, 1, 1, 0) != 0)
    {
      const char* message = lua_tostring(l, -1);
      const std::string excerpt = message == nullptr
                                    ? std::string("Rule hook execution failed")
                                    : LuauBoundedExcerpt(message, impl.limits.execution.maxDiagnosticLength);
      lua_settop(l, 0);
      if (impl.abortReason == AbortReason::PerCallSafepoints)
        return LuauResourceError("script.execution_budget_exhausted",
                                 "Rule hook per-call safepoint budget is exhausted");
      if (impl.abortReason == AbortReason::TotalSafepoints)
        return LuauResourceError("script.safepoint_total_exhausted", "Rule hook total safepoint budget is exhausted");
      if (impl.alloc.limitHit)
        return LuauResourceError("script.memory_budget_exhausted", "Rule-hook VM memory budget is exhausted");
      return LuauValidationError("script.hook_failed", excerpt);
    }
    const int type = lua_type(l, -1);
    if (type == LUA_TNUMBER)
    {
      const double number = lua_tonumber(l, -1);
      if (!std::isfinite(number) || std::floor(number) != number || number < -9007199254740992.0 ||
          number > 9007199254740992.0)
        return LuauValidationError("script.invalid_hook_output", "Hook numeric output must be an exact signed integer");
      out = RuleHookValue::FromInteger(static_cast<std::int64_t>(number));
    }
    else if (type == LUA_TBOOLEAN)
    {
      out = RuleHookValue::FromBoolean(lua_toboolean(l, -1) != 0);
    }
    else if (type == LUA_TSTRING)
    {
      std::size_t length = 0;
      const char* text = lua_tolstring(l, -1, &length);
      if (text == nullptr)
        return LuauValidationError("script.invalid_hook_output", "Hook string output is unavailable");
      if (length > impl.limits.maxStringBytes)
        return LuauResourceError("script.hook_output_limit_exceeded", "Hook string output exceeds the bounded length");
      out = RuleHookValue::FromString(std::string(text, length));
    }
    else if (type == LUA_TTABLE)
    {
      const int length = static_cast<int>(lua_objlen(l, -1));
      if (length < 0 || static_cast<std::size_t>(length) > impl.limits.maxIntegers)
        return LuauResourceError("script.hook_output_limit_exceeded",
                                 "Hook integer-list output exceeds the bounded length");
      std::vector<std::int64_t> values;
      values.reserve(static_cast<std::size_t>(length));
      std::size_t entries = 0;
      lua_pushnil(l);
      while (lua_next(l, -2) != 0)
      {
        ++entries;
        lua_pop(l, 1);
        if (entries > static_cast<std::size_t>(length))
        {
          lua_settop(l, 0);
          return LuauValidationError("script.invalid_hook_output", "Hook table output must be a dense integer array");
        }
      }
      for (int index = 1; index <= length; ++index)
      {
        lua_rawgeti(l, -1, index);
        if (lua_type(l, -1) != LUA_TNUMBER)
        {
          lua_settop(l, 0);
          return LuauValidationError("script.invalid_hook_output", "Hook table output must be a dense integer array");
        }
        const double number = lua_tonumber(l, -1);
        lua_pop(l, 1);
        if (!std::isfinite(number) || std::floor(number) != number || number < -9007199254740992.0 ||
            number > 9007199254740992.0)
        {
          lua_settop(l, 0);
          return LuauValidationError("script.invalid_hook_output", "Hook table elements must be exact signed integers");
        }
        values.push_back(static_cast<std::int64_t>(number));
      }
      out = RuleHookValue::FromIntegers(std::move(values));
    }
    else
    {
      lua_settop(l, 0);
      return LuauValidationError("script.invalid_hook_output", "Hook '" + std::string(function) + "' output type " +
                                                                 std::to_string(type) +
                                                                 " is not integer, boolean, string or integer list");
    }
    lua_settop(l, 0);
  }
  catch (const std::exception&)
  {
    lua_settop(impl.vm, baseTop);
    if (impl.alloc.limitHit)
      return LuauResourceError("script.memory_budget_exhausted", "Rule-hook VM memory budget is exhausted");
    return LuauValidationError("script.hook_failed", "Rule hook execution failed");
  }
  lua_settop(impl.vm, baseTop);
  return Core::Status::Ok();
}

RuleHookStats RuleRuntime::Stats() const noexcept
{
  if (impl_ == nullptr)
    return {};
  RuleHookStats stats;
  stats.invocations = impl_->invocations;
  stats.safepointsTotal = impl_->safepointsTotal;
  stats.vmMemoryBytes = impl_->alloc.bytes;
  stats.vmPeakMemoryBytes = impl_->alloc.peak;
  stats.compiledBytes = impl_->compiledBytes;
  stats.capabilities = impl_->capabilities;
  return stats;
}

const Content::ContentID& RuleRuntime::ScriptID() const noexcept
{
  static const Content::ContentID Empty{};
  return impl_ == nullptr ? Empty : impl_->scriptID;
}

const RuleHookLimits& RuleRuntime::Limits() const noexcept
{
  static const RuleHookLimits Defaults{};
  return impl_ == nullptr ? Defaults : impl_->limits;
}

} // namespace CT::Scripting
