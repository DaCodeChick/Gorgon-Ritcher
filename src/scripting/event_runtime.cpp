#include "luau_infrastructure.hpp"

#include <ct/core/ascii.hpp>
#include <ct/core/hash.hpp>
#include <ct/scripting/event_runtime.hpp>

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#if defined(LUA_USE_LONGJMP) && LUA_USE_LONGJMP
#  error "CT::Scripting requires a Luau VM built with C++ exception error handling"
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

namespace CT::Scripting
{

namespace
{

struct CapabilityName final
{
  Capability capability;
  const char* token;
};

constexpr CapabilityName CapabilityNames[] = {
  {Capability::TimeRead, "time.read"},     {Capability::StateRead, "state.read"},
  {Capability::StateWrite, "state.write"}, {Capability::ActorInspect, "actor.inspect"},
  {Capability::RNGDraw, "rng.draw"},       {Capability::WaitRequest, "wait.request"},
  {Capability::EventEmit, "event.emit"},   {Capability::FieldRead, "field.read"},
  {Capability::FieldWrite, "field.write"}, {Capability::PresentationEmit, "presentation.emit"},
  {Capability::RulesHook, "rules.hook"},
};

Core::Status ScriptRefused(std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Refused, std::move(code), std::move(message));
}

std::string FirstStatusMessage(const Core::Status& status)
{
  const auto& diagnostics = status.Diagnostics();
  if (diagnostics.empty())
    return "host operation failed";
  return diagnostics.front().message;
}

std::string FirstStatusCode(const Core::Status& status)
{
  const auto& diagnostics = status.Diagnostics();
  if (diagnostics.empty())
    return "script.host_error";
  return diagnostics.front().code;
}

std::int64_t ClampToI64(std::uint64_t value) noexcept
{
  if (std::in_range<std::int64_t>(value))
    return static_cast<std::int64_t>(value);
  return std::numeric_limits<std::int64_t>::max();
}

std::string AppendCanonical(std::string_view text)
{
  constexpr char Digits[] = "0123456789ABCDEF";
  std::string out;
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (Core::IsAsciiPrintable(value) && character != '\\' && character != ' ')
      out.push_back(character);
    else
    {
      out += "\\x";
      out.push_back(Digits[(value >> 4u) & 0x0Fu]);
      out.push_back(Digits[value & 0x0Fu]);
    }
  }
  return out;
}

std::uint32_t LineFromMessage(std::string_view message)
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

const char* ToString(Capability capability) noexcept
{
  for (const CapabilityName& entry : CapabilityNames)
    if (entry.capability == capability)
      return entry.token;
  return "time.read";
}

std::optional<Capability> CapabilityFromToken(std::string_view token) noexcept
{
  for (const CapabilityName& entry : CapabilityNames)
    if (token == entry.token)
      return entry.capability;
  return std::nullopt;
}

const char* ToString(ContextState state) noexcept
{
  switch (state)
  {
    case ContextState::Queued:
      return "queued";
    case ContextState::Running:
      return "running";
    case ContextState::Waiting:
      return "waiting";
    case ContextState::Completed:
      return "completed";
    case ContextState::Failed:
      return "failed";
    case ContextState::Cancelled:
      return "cancelled";
    case ContextState::Invalidated:
      return "invalidated";
  }
  return "queued";
}

/// @cond INTERNAL
struct EventRuntime::Impl final
{
  struct CompiledScript final
  {
    Content::ContentID scriptID{};
    std::string sourcePath{};
    std::string entry{};
    std::string chunkname{};
    CapabilityMask requestedMask{0};
    std::uint32_t hostAPIVersion{1};
    std::vector<char> bytecode{};
  };

  struct Lifetime final
  {
  };

  struct Context final
  {
    Impl* owner{nullptr};
    ContextID id{0};
    ContextState state{ContextState::Queued};
    Content::ContentID eventID{};
    Content::ContentID scriptID{};
    std::string trigger{};
    const CompiledScript* compiled{nullptr};
    bool hasActor{false};
    Sim::EntityID actor{};
    std::uint64_t createdTick{0};
    std::uint64_t waitDeadline{0};
    std::uint32_t nestingDepth{0};
    CapabilityMask capabilities{0};
    std::uint64_t resumes{0};
    std::uint64_t safepointsTotal{0};
    std::uint64_t stepsResume{0};
    std::uint64_t hostCalls{0};
    int threadRef{LUA_NOREF};
    lua_State* thread{nullptr};
    bool threadPrepared{false};
    bool waitRequested{false};
    bool probe{false};
    bool preparePhase{false};
    std::string abortCode{};
    std::string abortMessage{};
    std::uint32_t abortLine{0};
    std::string diagnosticCode{};
    std::string diagnosticMessage{};
    std::uint32_t diagnosticLine{0};
    Core::FNV1a64Hasher ledgerHash{};
  };

  const Content::ResolvedContent* resolved{nullptr};
  Sim::Simulation* simulation{nullptr};
  HostCallbacks host{};
  ExecutionLimits limits{};
  LuauAllocState alloc{};
  lua_State* vm{nullptr};
  std::shared_ptr<Lifetime> lifetime{};
  std::map<std::string, const Content::EventDefinition*> events{};
  std::map<Content::ContentID, CompiledScript> compiled{};
  std::map<Content::ContentID, CapabilityMask> grants{};
  std::map<ContextID, std::unique_ptr<Context>> contexts{};
  ContextID nextContextID{1};
  Context* active{nullptr};
  Sim::SimulationContext* simulationContext{nullptr};
  std::vector<ContextID>* worklist{nullptr};
  ContextID lastResumedContextID{0};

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

  static void InterruptCallback(lua_State* l, int gc);
  static int HostTime(lua_State* l);
  static int HostCounter(lua_State* l);
  static int HostFlag(lua_State* l);
  static int HostSetCounter(lua_State* l);
  static int HostSetFlag(lua_State* l);
  static int HostActor(lua_State* l);
  static int HostRandom(lua_State* l);
  static int HostWait(lua_State* l);
  static int HostEmit(lua_State* l);
  static int HostFieldPlace(lua_State* l);
  static int HostFieldLeader(lua_State* l);
  static int HostFieldObjectSolid(lua_State* l);
  static int HostFieldObjectPresent(lua_State* l);
  static int HostFieldActorPresent(lua_State* l);
  static int HostFieldSetObjectSolid(lua_State* l);
  static int HostPresentationEmit(lua_State* l);

  static Context* ContextUpvalue(lua_State* l) noexcept
  {
    return static_cast<Context*>(lua_touserdata(l, lua_upvalueindex(1)));
  }

  static int Guarded(lua_State* l, int (Impl::*operation)(Context*, lua_State*))
  {
    Context* context = ContextUpvalue(l);
    if (context == nullptr || context->owner == nullptr)
    {
      luaL_error(l, "script host context is unavailable");
      return 0;
    }
    Impl* impl = context->owner;
    if (!context->abortCode.empty())
    {
      luaL_error(l, "script execution aborted");
      return 0;
    }
    return (impl->*operation)(context, l);
  }

  int CurrentLine(lua_State* l) const
  {
    for (int level = 0; level <= 2; ++level)
    {
      lua_Debug debug{};
      if (lua_getinfo(l, level, "l", &debug) != 0 && debug.currentline > 0)
        return debug.currentline;
    }
    return 0;
  }

  void RecordTrace(Sim::TraceEventKind kind, std::string_view label, std::int64_t value)
  {
    if (simulationContext != nullptr)
    {
      simulationContext->Record(kind, label, value);
      return;
    }
    if (simulation != nullptr)
      simulation->RecordTraceEvent(kind, label, value);
  }

  bool TracingEnabled() const noexcept
  {
    if (simulationContext != nullptr)
      return simulationContext->TracingEnabled();
    return simulation != nullptr && simulation->GetTraceOptions().enabled;
  }

  void TraceDenied(Capability capability, ContextID id)
  {
    if (!TracingEnabled())
      return;
    std::string label = "capability:";
    label += ToString(capability);
    RecordTrace(Sim::TraceEventKind::CapabilityDenied, label, ClampToI64(id));
  }

  void TraceBudget(std::string_view resource, ContextID id)
  {
    if (!TracingEnabled())
      return;
    RecordTrace(Sim::TraceEventKind::BudgetExhausted, resource, ClampToI64(id));
  }

  void TraceHost(std::string_view label, std::int64_t value)
  {
    if (!TracingEnabled())
      return;
    RecordTrace(Sim::TraceEventKind::HostOperation, label, value);
  }

  [[noreturn]] void RaiseHostError(lua_State* l, Context* context, std::string code, std::string message,
                                   std::uint32_t line)
  {
    if (context->abortCode.empty())
    {
      context->abortCode = std::move(code);
      context->abortMessage = LuauBoundedExcerpt(message, limits.maxDiagnosticLength);
      context->abortLine = line;
    }
    luaL_error(l, "script host operation refused");
    std::abort();
  }

  void RequireCapability(lua_State* l, Context* context, Capability capability, const char* operation)
  {
    if (context->probe || context->preparePhase || context->state != ContextState::Running ||
        simulationContext == nullptr)
    {
      RaiseHostError(l, context, "script.host_unavailable",
                     std::string("Host operation '") + operation + "' is not available in this execution phase", 0);
    }
    if ((context->capabilities & CapabilityBit(capability)) == 0)
    {
      TraceDenied(capability, context->id);
      RaiseHostError(l, context, "capability.denied",
                     std::string("Script does not hold capability '") + ToString(capability) + "'",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    if (context->hostCalls >= static_cast<std::uint64_t>(limits.maxHostCalls))
    {
      TraceBudget("host_calls", context->id);
      RaiseHostError(l, context, "script.host_call_budget_exhausted",
                     "Host call budget for this execution context is exhausted",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    ++context->hostCalls;
  }

  Core::Status InitializeVM()
  {
    return CreateSandboxedLuauVM(alloc, LuauVMSetup{limits.maxMemoryBytes, this, &Impl::InterruptCallback}, vm);
  }

  std::string ErrorMessage(lua_State* l) const
  {
    if (lua_gettop(l) > 0 && lua_type(l, -1) == LUA_TSTRING)
    {
      std::size_t length = 0;
      const char* text = lua_tolstring(l, -1, &length);
      if (text != nullptr)
        return LuauBoundedExcerpt(std::string_view(text, length), limits.maxDiagnosticLength);
    }
    return "Luau execution failed";
  }

  std::uint32_t ErrorLine(lua_State* l, std::string_view message) const
  {
    for (int level = 0; level <= 2; ++level)
    {
      lua_Debug debug{};
      if (lua_getinfo(l, level, "l", &debug) != 0 && debug.currentline > 0)
        return static_cast<std::uint32_t>(debug.currentline);
    }
    return LineFromMessage(message);
  }

  void InstallHostTable(lua_State* l, Context* context)
  {
    lua_newtable(l);
    auto add = [&](const char* name, lua_CFunction function)
    {
      lua_pushlightuserdata(l, context);
      lua_pushcclosure(l, function, name, 1);
      lua_setfield(l, -2, name);
    };
    add("time", &Impl::HostTime);
    add("counter", &Impl::HostCounter);
    add("flag", &Impl::HostFlag);
    add("set_counter", &Impl::HostSetCounter);
    add("set_flag", &Impl::HostSetFlag);
    add("actor", &Impl::HostActor);
    add("random", &Impl::HostRandom);
    add("wait", &Impl::HostWait);
    add("emit", &Impl::HostEmit);
    if (context->compiled != nullptr && context->compiled->hostAPIVersion >= 2u && host.fieldPlace != nullptr &&
        host.fieldLeader != nullptr && host.fieldObjectSolid != nullptr && host.fieldObjectPresent != nullptr &&
        host.fieldActorPresent != nullptr && host.fieldSetObjectSolid != nullptr)
    {
      lua_newtable(l);
      add("place", &Impl::HostFieldPlace);
      add("leader", &Impl::HostFieldLeader);
      add("object_solid", &Impl::HostFieldObjectSolid);
      add("object_present", &Impl::HostFieldObjectPresent);
      add("actor_present", &Impl::HostFieldActorPresent);
      add("set_object_solid", &Impl::HostFieldSetObjectSolid);
      lua_setreadonly(l, -1, 1);
      lua_setfield(l, -2, "field");
    }
    if (context->compiled != nullptr && context->compiled->hostAPIVersion >= 3u && host.presentationEmit != nullptr)
    {
      lua_newtable(l);
      add("emit", &Impl::HostPresentationEmit);
      lua_setreadonly(l, -1, 1);
      lua_setfield(l, -2, "presentation");
    }
    lua_setreadonly(l, -1, 1);
    lua_setfield(l, LUA_GLOBALSINDEX, "host");
  }

  void PrepareThreadEnvironment(lua_State* l, Context* context)
  {
    luaL_sandboxthread(l);
    lua_setsafeenv(l, LUA_GLOBALSINDEX, 0);
    InstallHostTable(l, context);
    lua_setsafeenv(l, LUA_GLOBALSINDEX, 1);
  }

  bool PushEntryFunction(lua_State* l, std::string_view entry)
  {
    const std::size_t firstDot = entry.find('.');
    const std::string_view first = entry.substr(0, firstDot == std::string_view::npos ? entry.size() : firstDot);
    std::string name(first);
    lua_getfield(l, LUA_GLOBALSINDEX, name.c_str());
    if (firstDot == std::string_view::npos)
    {
      if (!lua_isfunction(l, -1))
      {
        lua_pop(l, 1);
        return false;
      }
      return true;
    }
    if (!lua_istable(l, -1))
    {
      lua_pop(l, 1);
      return false;
    }
    std::size_t start = firstDot + 1u;
    while (start <= entry.size())
    {
      const std::size_t dot = entry.find('.', start);
      const std::size_t end = dot == std::string_view::npos ? entry.size() : dot;
      name.assign(entry.substr(start, end - start));
      lua_getfield(l, -1, name.c_str());
      lua_remove(l, -2);
      if (dot == std::string_view::npos)
      {
        if (!lua_isfunction(l, -1))
        {
          lua_pop(l, 1);
          return false;
        }
        return true;
      }
      if (!lua_istable(l, -1))
      {
        lua_pop(l, 1);
        return false;
      }
      start = dot + 1u;
    }
    lua_pop(l, 1);
    return false;
  }

  Core::Status RunTopLevel(Context& context, lua_State* loader, const CompiledScript& script, std::uint32_t& line)
  {
    if (loader == nullptr)
      return LuauValidationError("script.load_failed", "Script loader thread is unavailable");
    int loadStatus = 0;
    try
    {
      loadStatus = luau_load(loader, script.chunkname.c_str(), script.bytecode.data(), script.bytecode.size(), 0);
    }
    catch (const std::exception&)
    {
      if (alloc.limitHit)
        return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return LuauValidationError("script.load_failed", "Luau bytecode loading failed");
    }
    if (loadStatus != 0)
    {
      const std::string message = ErrorMessage(loader);
      line = ErrorLine(loader, message);
      if (alloc.limitHit || loadStatus == LUA_ERRMEM)
        return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return LuauValidationError("script.load_failed", message);
    }
    context.preparePhase = true;
    int callStatus = 0;
    try
    {
      callStatus = lua_pcall(loader, 0, 0, 0);
    }
    catch (const std::exception&)
    {
      context.preparePhase = false;
      if (alloc.limitHit)
        return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return LuauValidationError("script.load_failed", "Luau module loading failed");
    }
    context.preparePhase = false;
    if (alloc.limitHit)
      return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
    if (!context.abortCode.empty())
    {
      line = context.abortLine;
      return LuauValidationError(context.abortCode, context.abortMessage);
    }
    if (callStatus != 0)
    {
      const std::string message = ErrorMessage(loader);
      line = ErrorLine(loader, message);
      if (callStatus == LUA_ERRMEM)
        return LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted during loading");
      return LuauValidationError("script.load_failed", message);
    }
    return Core::Status::Ok();
  }

  Core::Status ProbeScript(const CompiledScript& script)
  {
    if (vm == nullptr)
      return LuauValidationError("script.vm_unavailable", "Luau VM is unavailable");
    const int baseTop = lua_gettop(vm);
    Context probe;
    probe.owner = this;
    probe.probe = true;
    probe.state = ContextState::Running;
    probe.scriptID = script.scriptID;
    probe.trigger = "probe";
    probe.compiled = &script;
    Context* previousActive = active;
    active = &probe;
    alloc.limitHit = false;
    Core::Status status = Core::Status::Ok();
    try
    {
      lua_State* loader = lua_newthread(vm);
      if (loader == nullptr)
      {
        status = LuauResourceError("script.memory_budget_exhausted", "Unable to allocate a Luau loader thread");
      }
      else
      {
        PrepareThreadEnvironment(loader, &probe);
        std::uint32_t line = 0;
        status = RunTopLevel(probe, loader, script, line);
        if (status && !PushEntryFunction(loader, script.entry))
          status = LuauValidationError("script.invalid_entry", "Entry function '" + script.entry +
                                                                 "' is not defined by script '" +
                                                                 script.scriptID.Canonical() + "'");
      }
    }
    catch (const std::exception&)
    {
      if (alloc.limitHit)
        status =
          LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted while validating");
      else
        status = LuauValidationError("script.load_failed", "Luau module validation failed");
    }
    lua_settop(vm, baseTop);
    active = previousActive;
    return status;
  }

  Core::Status PrepareExecution(Context& context)
  {
    if (context.compiled == nullptr || vm == nullptr)
      return LuauValidationError("script.load_failed", "Compiled script artifact is unavailable");
    const int baseTop = lua_gettop(vm);
    alloc.limitHit = false;
    Core::Status status = Core::Status::Ok();
    try
    {
      lua_State* loader = lua_newthread(vm);
      if (loader == nullptr)
      {
        status = LuauResourceError("script.memory_budget_exhausted", "Unable to allocate a Luau loader thread");
      }
      else
      {
        PrepareThreadEnvironment(loader, &context);
        std::uint32_t line = 0;
        status = RunTopLevel(context, loader, *context.compiled, line);
        if (!status && context.abortLine == 0)
          context.abortLine = line;
        if (status)
        {
          if (!PushEntryFunction(loader, context.compiled->entry))
          {
            status = LuauValidationError("script.invalid_entry", "Entry function '" + context.compiled->entry +
                                                                   "' is not defined by script '" +
                                                                   context.scriptID.Canonical() + "'");
          }
          else
          {
            lua_State* coroutine = lua_newthread(vm);
            if (coroutine == nullptr)
            {
              status =
                LuauResourceError("script.memory_budget_exhausted", "Unable to allocate a Luau execution thread");
            }
            else
            {
              PrepareThreadEnvironment(coroutine, &context);
              lua_xmove(loader, coroutine, 1);
              context.thread = coroutine;
              context.threadRef = lua_ref(vm, -1);
              context.threadPrepared = true;
            }
          }
        }
      }
    }
    catch (const std::exception&)
    {
      if (alloc.limitHit)
        status = LuauResourceError("script.memory_budget_exhausted", "Luau memory budget was exhausted while loading");
      else
        status = LuauValidationError("script.load_failed", "Luau module loading failed");
      context.thread = nullptr;
      context.threadRef = LUA_NOREF;
      context.threadPrepared = false;
    }
    lua_settop(vm, baseTop);
    return status;
  }

  void ReleaseThread(Context& context)
  {
    if (vm != nullptr && context.threadRef > LUA_REFNIL)
    {
      try
      {
        lua_unref(vm, context.threadRef);
      }
      catch (const std::exception&)
      {
      }
    }
    context.threadRef = LUA_NOREF;
    context.thread = nullptr;
    context.threadPrepared = false;
  }

  void RecordContextTerminal(const Context& context, Sim::TraceEventKind kind, std::string_view code)
  {
    if (!TracingEnabled())
      return;
    std::string label = context.trigger;
    if (!code.empty())
    {
      label.push_back(':');
      label += code;
    }
    RecordTrace(kind, label, ClampToI64(context.id));
  }

  void FinishFailure(Context& context, std::string code, std::string message, std::uint32_t line)
  {
    context.state = ContextState::Failed;
    context.waitRequested = false;
    context.waitDeadline = 0;
    context.diagnosticCode = std::move(code);
    context.diagnosticMessage = LuauBoundedExcerpt(message, limits.maxDiagnosticLength);
    context.diagnosticLine = line;
    ReleaseThread(context);
    RecordContextTerminal(context, Sim::TraceEventKind::EventFailed, context.diagnosticCode);
  }

  void FinishCompletion(Context& context)
  {
    context.state = ContextState::Completed;
    context.waitRequested = false;
    context.waitDeadline = 0;
    context.diagnosticCode.clear();
    context.diagnosticMessage.clear();
    context.diagnosticLine = 0;
    ReleaseThread(context);
    RecordContextTerminal(context, Sim::TraceEventKind::EventCompleted, {});
  }

  void InvalidateContext(Context& context, std::string code, std::string message)
  {
    context.state = ContextState::Invalidated;
    context.waitRequested = false;
    context.waitDeadline = 0;
    context.diagnosticCode = std::move(code);
    context.diagnosticMessage = LuauBoundedExcerpt(message, limits.maxDiagnosticLength);
    ReleaseThread(context);
    RecordContextTerminal(context, Sim::TraceEventKind::ContextInvalidated, context.diagnosticCode);
  }

  void PruneTerminalContexts()
  {
    while (contexts.size() >= limits.maxContexts)
    {
      auto oldest = contexts.end();
      for (auto iterator = contexts.begin(); iterator != contexts.end(); ++iterator)
      {
        const Context& context = *iterator->second;
        const bool terminal = context.state == ContextState::Completed || context.state == ContextState::Failed ||
                              context.state == ContextState::Cancelled || context.state == ContextState::Invalidated;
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

  void QueueContext(const Content::EventDefinition& event, bool hasActor, Sim::EntityID actor, std::uint32_t depth,
                    ContextID& out)
  {
    if (contexts.size() >= limits.maxContexts)
      PruneTerminalContexts();
    auto scriptIterator = compiled.find(event.script.target);
    if (scriptIterator == compiled.end())
      throw std::runtime_error("compiled script is unavailable for event");
    auto context = std::make_unique<Context>();
    context->owner = this;
    context->id = nextContextID++;
    context->state = ContextState::Queued;
    context->eventID = event.id;
    context->scriptID = scriptIterator->first;
    context->trigger = event.trigger;
    context->compiled = &scriptIterator->second;
    context->hasActor = hasActor;
    context->actor = actor;
    context->createdTick = simulationContext != nullptr ? simulationContext->TickIndex()
                                                        : (simulation != nullptr ? simulation->CurrentTick() : 0);
    context->nestingDepth = depth;
    const auto grant = grants.find(event.script.target);
    const CapabilityMask grantMask = grant == grants.end() ? 0 : grant->second;
    context->capabilities = scriptIterator->second.requestedMask & grantMask;
    const ContextID id = context->id;
    contexts.emplace(id, std::move(context));
    out = id;
    if (TracingEnabled())
    {
      RecordTrace(Sim::TraceEventKind::ContextCreated, event.trigger, ClampToI64(id));
      RecordTrace(Sim::TraceEventKind::InvocationQueued, event.trigger, ClampToI64(id));
    }
    if (worklist != nullptr)
      worklist->push_back(id);
  }

  Core::Status EnqueueTrigger(std::string_view trigger, bool hasActor, Sim::EntityID actor, std::uint32_t depth,
                              ContextID& out)
  {
    const auto iterator = events.find(std::string(trigger));
    if (iterator == events.end())
      return ScriptRefused("event.unknown_trigger", "Unknown event trigger '" + std::string(trigger) + "'");
    const Content::EventDefinition& event = *iterator->second;
    if (event.context == Content::EventContextKind::Actor && !hasActor)
      return ScriptRefused("event.actor_required", "Actor-scoped event '" + event.trigger + "' requires a live actor");
    if (event.context == Content::EventContextKind::Campaign && hasActor)
      return ScriptRefused("event.actor_not_allowed",
                           "Campaign-scoped event '" + event.trigger + "' does not accept an actor");
    if (hasActor && (simulation == nullptr || !simulation->Entities().IsAlive(actor)))
      return LuauValidationError("event.invalid_actor", "Actor handle is not a live entity of this session");
    if (static_cast<std::size_t>(depth) > limits.maxNestingDepth)
      return LuauResourceError("script.nesting_budget_exhausted", "Nested event invocation depth is exhausted");
    if (contexts.size() >= limits.maxContexts)
      PruneTerminalContexts();
    if (contexts.size() >= limits.maxContexts || limits.maxContexts == 0)
      return LuauResourceError("script.context_limit_exceeded", "Execution context limit is exhausted");
    try
    {
      QueueContext(event, hasActor, actor, depth, out);
    }
    catch (const std::exception&)
    {
      return LuauValidationError("script.load_failed", "Unable to create execution context");
    }
    return Core::Status::Ok();
  }

  void ResumeContext(Context& context, Sim::SimulationContext& simCtx)
  {
    context.state = ContextState::Running;
    context.waitRequested = false;
    context.waitDeadline = 0;
    context.stepsResume = 0;
    context.preparePhase = false;
    context.abortCode.clear();
    context.abortMessage.clear();
    context.abortLine = 0;
    alloc.limitHit = false;
    simulationContext = &simCtx;
    Context* previousActive = active;
    active = &context;
    if (!context.threadPrepared)
    {
      const Core::Status prepared = PrepareExecution(context);
      if (!prepared)
      {
        const std::string code = FirstStatusCode(prepared);
        const std::string message = FirstStatusMessage(prepared);
        if (code == "script.memory_budget_exhausted")
          TraceBudget("memory", context.id);
        active = previousActive;
        FinishFailure(context, code, message, context.abortLine);
        simulationContext = nullptr;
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
      status = alloc.limitHit ? LUA_ERRMEM : LUA_ERRRUN;
    }
    if (alloc.limitHit || status == LUA_ERRMEM)
    {
      TraceBudget("memory", context.id);
      active = previousActive;
      FinishFailure(context, "script.memory_budget_exhausted", "Luau VM memory budget was exhausted", 0);
      simulationContext = nullptr;
      return;
    }
    if (!context.abortCode.empty())
    {
      const std::string code = context.abortCode;
      const std::string message = context.abortMessage;
      const std::uint32_t line = context.abortLine;
      if (code == "script.step_budget_exhausted")
        TraceBudget("safepoints", context.id);
      active = previousActive;
      FinishFailure(context, code, message, line);
      simulationContext = nullptr;
      return;
    }
    if (status == LUA_OK)
    {
      active = previousActive;
      FinishCompletion(context);
      simulationContext = nullptr;
      return;
    }
    if (status == LUA_YIELD)
    {
      active = previousActive;
      if (context.waitRequested && context.state == ContextState::Waiting)
      {
        simulationContext = nullptr;
        return;
      }
      FinishFailure(context, "script.invalid_yield", "Script yielded without a host wait request", 0);
      simulationContext = nullptr;
      return;
    }
    const std::string message = ErrorMessage(context.thread);
    const std::uint32_t line = ErrorLine(context.thread, message);
    active = previousActive;
    FinishFailure(context, "script.runtime_error", message, line);
    simulationContext = nullptr;
  }

  Core::Status RunTick(Sim::SimulationContext& simCtx)
  {
    if (contexts.empty())
      return Core::Status::Ok();
    simulationContext = &simCtx;
    const Sim::Tick tick = simCtx.TickIndex();
    for (auto& [id, contextPtr] : contexts)
    {
      (void)id;
      Context& context = *contextPtr;
      if (!context.hasActor || simulation->Entities().IsAlive(context.actor))
        continue;
      if (context.state == ContextState::Queued || context.state == ContextState::Waiting)
        InvalidateContext(context, "actor.invalidated", "Actor subject was destroyed before resumption");
    }
    std::vector<ContextID> ready;
    for (const auto& [id, context] : contexts)
      if (context->state == ContextState::Queued ||
          (context->state == ContextState::Waiting && context->waitDeadline <= tick))
        ready.push_back(id);
    if (!ready.empty())
    {
      const auto start = std::upper_bound(ready.begin(), ready.end(), lastResumedContextID);
      std::rotate(ready.begin(), start, ready.end());
    }
    std::vector<ContextID> work;
    work.reserve(ready.size());
    for (const ContextID id : ready)
      work.push_back(id);
    std::vector<ContextID>* previousWorklist = worklist;
    worklist = &work;
    std::size_t resumed = 0;
    std::size_t index = 0;
    while (index < work.size() && resumed < limits.maxResumesPerTick)
    {
      const ContextID id = work[index++];
      const auto iterator = contexts.find(id);
      if (iterator == contexts.end())
        continue;
      Context& context = *iterator->second;
      if (context.state != ContextState::Queued && context.state != ContextState::Waiting)
        continue;
      if (context.state == ContextState::Waiting && context.waitDeadline > tick)
        continue;
      if (context.hasActor && !simulation->Entities().IsAlive(context.actor))
      {
        InvalidateContext(context, "actor.invalidated", "Actor subject was destroyed before resumption");
        continue;
      }
      if (TracingEnabled())
        RecordTrace(Sim::TraceEventKind::ContextResumed, context.trigger, ClampToI64(context.id));
      lastResumedContextID = context.id;
      ++resumed;
      ResumeContext(context, simCtx);
    }
    worklist = previousWorklist;
    simulationContext = nullptr;
    return Core::Status::Ok();
  }

  void AppendContextText(std::string& out, const Context& context) const
  {
    out += "context id=";
    out += std::to_string(context.id);
    out += " state=";
    out += ToString(context.state);
    out += " event=";
    out += context.eventID.Canonical();
    out += " script=";
    out += context.scriptID.Canonical();
    out += " trigger=";
    out += AppendCanonical(context.trigger);
    out += " depth=";
    out += std::to_string(context.nestingDepth);
    out += " actor=";
    if (context.hasActor)
    {
      bool found = false;
      const std::span<const Sim::EntityID> alive =
        simulation == nullptr ? std::span<const Sim::EntityID>{} : simulation->Entities().AliveEntities();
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
    out += std::to_string(context.createdTick);
    out += " deadline=";
    out += std::to_string(context.waitDeadline);
    out += " capabilities=";
    out += std::to_string(context.capabilities);
    out += " resumes=";
    out += std::to_string(context.resumes);
    out += " safepoints=";
    out += std::to_string(context.safepointsTotal);
    out += " host_calls=";
    out += std::to_string(context.hostCalls);
    out += " diagnostic=";
    out += AppendCanonical(context.diagnosticCode);
    out += " ledger=";
    out += std::to_string(context.ledgerHash.Value());
    out += '\n';
  }

  static EventContextInfo ContextInfo(ContextID id, const Context& context)
  {
    EventContextInfo info;
    info.id = id;
    info.state = context.state;
    info.eventID = context.eventID;
    info.scriptID = context.scriptID;
    info.trigger = context.trigger;
    if (context.compiled != nullptr)
    {
      info.sourcePath = context.compiled->sourcePath;
      info.entry = context.compiled->entry;
    }
    info.hasActor = context.hasActor;
    info.actor = context.actor;
    info.createdTick = context.createdTick;
    info.waitDeadline = context.waitDeadline;
    info.nestingDepth = context.nestingDepth;
    info.capabilities = context.capabilities;
    info.resumes = context.resumes;
    info.safepointsTotal = context.safepointsTotal;
    info.hostCalls = context.hostCalls;
    info.diagnosticCode = context.diagnosticCode;
    info.diagnosticMessage = context.diagnosticMessage;
    info.diagnosticLine = context.diagnosticLine;
    return info;
  }

  static void MixSemantic(Context& context, std::string_view operation, std::string_view key,
                          std::int64_t value) noexcept
  {
    context.ledgerHash.Update(operation);
    context.ledgerHash.Update("|");
    context.ledgerHash.Update(key);
    context.ledgerHash.Update("|");
    const std::string number = std::to_string(value);
    context.ledgerHash.Update(number);
    context.ledgerHash.Update(";");
  }

  bool ReadContentIDArgument(lua_State* l, Context* context, int index, const char* operation, Content::ContentID& out)
  {
    if (lua_type(l, index) != LUA_TSTRING)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' requires a content identity string",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    std::size_t length = 0;
    const char* text = lua_tolstring(l, index, &length);
    if (text == nullptr)
      RaiseHostError(l, context, "script.invalid_argument", "Missing content identity argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    const Core::Status parsed = Content::ContentID::Parse(std::string_view(text, length), out);
    if (!parsed)
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' received an invalid content identity",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    return true;
  }

  bool ReadNumberArgument(lua_State* l, Context* context, int index, const char* operation, double& out)
  {
    if (lua_type(l, index) != LUA_TNUMBER)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' requires a numeric argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    out = lua_tonumber(l, index);
    if (!std::isfinite(out))
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' requires a finite number",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    return true;
  }

  bool ReadIntegerArgument(lua_State* l, Context* context, int index, const char* operation, std::int64_t& out)
  {
    double number = 0;
    ReadNumberArgument(l, context, index, operation, number);
    if (std::trunc(number) != number || number < -9007199254740992.0 || number > 9007199254740992.0)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' requires an exact integer argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    out = static_cast<std::int64_t>(number);
    return true;
  }

  int OperationTime(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::TimeRead, "time");
    if (simulationContext == nullptr)
      RaiseHostError(l, context, "script.host_unavailable", "Logical time is unavailable", 0);
    const Sim::Tick tick = simulationContext->TickIndex();
    lua_pushnumber(l, static_cast<double>(tick));
    MixSemantic(*context, "time", "", ClampToI64(tick));
    TraceHost("time", ClampToI64(tick));
    return 1;
  }

  int OperationCounter(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::StateRead, "counter");
    Content::ContentID id;
    ReadContentIDArgument(l, context, 1, "counter", id);
    std::int64_t value = 0;
    const Core::Status status = host.readCounter(host.context, id, value);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    lua_pushnumber(l, static_cast<double>(value));
    MixSemantic(*context, "counter", id.Canonical(), value);
    if (TracingEnabled())
    {
      std::string label = "counter:";
      label += id.Canonical();
      TraceHost(label, value);
    }
    return 1;
  }

  int OperationFlag(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::StateRead, "flag");
    Content::ContentID id;
    ReadContentIDArgument(l, context, 1, "flag", id);
    bool value = false;
    const Core::Status status = host.readFlag(host.context, id, value);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    lua_pushboolean(l, value ? 1 : 0);
    MixSemantic(*context, "flag", id.Canonical(), value ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "flag:";
      label += id.Canonical();
      TraceHost(label, value ? 1 : 0);
    }
    return 1;
  }

  int OperationSetCounter(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::StateWrite, "set_counter");
    Content::ContentID id;
    ReadContentIDArgument(l, context, 1, "set_counter", id);
    std::int64_t value = 0;
    ReadIntegerArgument(l, context, 2, "set_counter", value);
    const Core::Status status = host.writeCounter(host.context, id, value);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "set_counter", id.Canonical(), value);
    if (TracingEnabled())
    {
      std::string label = "set_counter:";
      label += id.Canonical();
      TraceHost(label, value);
    }
    return 0;
  }

  int OperationSetFlag(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::StateWrite, "set_flag");
    Content::ContentID id;
    ReadContentIDArgument(l, context, 1, "set_flag", id);
    if (lua_type(l, 2) != LUA_TBOOLEAN)
    {
      RaiseHostError(l, context, "script.invalid_argument", "Host operation 'set_flag' requires a boolean argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    const bool value = lua_toboolean(l, 2) != 0;
    const Core::Status status = host.writeFlag(host.context, id, value);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "set_flag", id.Canonical(), value ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "set_flag:";
      label += id.Canonical();
      TraceHost(label, value ? 1 : 0);
    }
    return 0;
  }

  std::string ReadNameArgument(lua_State* l, Context* context, int index, const char* operation)
  {
    if (lua_type(l, index) != LUA_TSTRING)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' requires a name string",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    std::size_t length = 0;
    const char* text = lua_tolstring(l, index, &length);
    if (text == nullptr || length == 0 || length > 128)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     std::string("Host operation '") + operation + "' received an invalid name",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    return std::string(text, length);
  }

  int OperationFieldPlace(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldRead, "field.place");
    std::string place;
    const Core::Status status = host.fieldPlace(host.context, place);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "field.place", place, 0);
    if (TracingEnabled())
    {
      std::string label = "field.place:";
      label += place;
      TraceHost(label, 0);
    }
    lua_pushlstring(l, place.data(), place.size());
    return 1;
  }

  int OperationFieldLeader(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldRead, "field.leader");
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint64_t steps = 0;
    const Core::Status status = host.fieldLeader(host.context, x, y, steps);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    lua_newtable(l);
    lua_pushnumber(l, static_cast<double>(x));
    lua_setfield(l, -2, "x");
    lua_pushnumber(l, static_cast<double>(y));
    lua_setfield(l, -2, "y");
    lua_pushnumber(l, static_cast<double>(steps));
    lua_setfield(l, -2, "steps");
    MixSemantic(*context, "field.leader", std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(steps), 0);
    if (TracingEnabled())
    {
      std::string label = "field.leader:" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(steps);
      TraceHost(label, 0);
    }
    return 1;
  }

  int OperationFieldObjectSolid(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldRead, "field.object_solid");
    const std::string name = ReadNameArgument(l, context, 1, "field.object_solid");
    bool solid = false;
    const Core::Status status = host.fieldObjectSolid(host.context, name, solid);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "field.object_solid:" + name, "value", solid ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "field.object_solid:";
      label += name;
      TraceHost(label, solid ? 1 : 0);
    }
    lua_pushboolean(l, solid ? 1 : 0);
    return 1;
  }

  int OperationFieldObjectPresent(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldRead, "field.object_present");
    const std::string name = ReadNameArgument(l, context, 1, "field.object_present");
    bool present = false;
    const Core::Status status = host.fieldObjectPresent(host.context, name, present);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "field.object_present:" + name, "value", present ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "field.object_present:";
      label += name;
      TraceHost(label, present ? 1 : 0);
    }
    lua_pushboolean(l, present ? 1 : 0);
    return 1;
  }

  int OperationFieldActorPresent(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldRead, "field.actor_present");
    const std::string name = ReadNameArgument(l, context, 1, "field.actor_present");
    bool present = false;
    const Core::Status status = host.fieldActorPresent(host.context, name, present);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "field.actor_present:" + name, "value", present ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "field.actor_present:";
      label += name;
      TraceHost(label, present ? 1 : 0);
    }
    lua_pushboolean(l, present ? 1 : 0);
    return 1;
  }

  int OperationPresentationEmit(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::PresentationEmit, "presentation.emit");
    const std::string key = ReadNameArgument(l, context, 1, "presentation.emit");
    const Core::Status tokenStatus = Content::ValidateCapabilityToken(key);
    if (!tokenStatus)
      RaiseHostError(l, context, "script.invalid_argument",
                     "Host operation 'presentation.emit' requires a lowercase dot-separated signal token",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    const Core::Status status = host.presentationEmit(host.context, key);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "presentation.emit:" + key, "signal", 0);
    if (TracingEnabled())
    {
      std::string label = "presentation.emit:";
      label += key;
      TraceHost(label, 0);
    }
    return 0;
  }

  int OperationFieldSetObjectSolid(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::FieldWrite, "field.set_object_solid");
    const std::string name = ReadNameArgument(l, context, 1, "field.set_object_solid");
    if (lua_type(l, 2) != LUA_TBOOLEAN)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     "Host operation 'field.set_object_solid' requires a boolean argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    const bool solid = lua_toboolean(l, 2) != 0;
    const Core::Status status = host.fieldSetObjectSolid(host.context, name, solid);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    MixSemantic(*context, "field.set_object_solid:" + name, "value", solid ? 1 : 0);
    if (TracingEnabled())
    {
      std::string label = "field.set_object_solid:";
      label += name;
      TraceHost(label, solid ? 1 : 0);
    }
    return 0;
  }

  int OperationActor(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::ActorInspect, "actor");
    if (!context->hasActor)
      RaiseHostError(l, context, "actor.not_scoped", "Host operation 'actor' requires an actor-scoped context",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    Sim::EntityPayload payload{};
    bool hasPayload = false;
    const Core::Status status = host.actorInfo(host.context, context->actor, payload, hasPayload);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    lua_newtable(l);
    lua_pushnumber(l, static_cast<double>(context->actor.Index()));
    lua_setfield(l, -2, "index");
    lua_pushnumber(l, static_cast<double>(context->actor.Generation()));
    lua_setfield(l, -2, "generation");
    if (hasPayload)
    {
      lua_pushnumber(l, static_cast<double>(payload.tag));
      lua_setfield(l, -2, "tag");
      lua_pushnumber(l, static_cast<double>(payload.value));
      lua_setfield(l, -2, "value");
    }
    bool hasOrdinal = false;
    std::int64_t ordinal = 0;
    if (simulation != nullptr)
    {
      const std::span<const Sim::EntityID> alive = simulation->Entities().AliveEntities();
      for (std::size_t index = 0; index < alive.size(); ++index)
      {
        if (alive[index] == context->actor)
        {
          ordinal = static_cast<std::int64_t>(index);
          hasOrdinal = true;
          break;
        }
      }
    }
    MixSemantic(*context, "actor", hasOrdinal ? std::to_string(ordinal) : "stale",
                hasPayload ? ClampToI64(payload.tag) : 0);
    if (hasPayload)
      MixSemantic(*context, "actor_payload", "", payload.value);
    if (TracingEnabled())
      TraceHost("actor", static_cast<std::int64_t>(context->actor.Index()));
    return 1;
  }

  int OperationRandom(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::RNGDraw, "random");
    if (simulationContext == nullptr)
      RaiseHostError(l, context, "script.host_unavailable", "Deterministic RNG is unavailable", 0);
    std::int64_t requested = 0;
    ReadIntegerArgument(l, context, 1, "random", requested);
    if (requested < 1 || requested > 1000000000)
    {
      RaiseHostError(l, context, "script.invalid_argument",
                     "Host operation 'random' requires a bound between 1 and 1000000000",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    std::uint64_t drawn = 0;
    const Core::Status status =
      simulationContext->DrawBounded("campaign", static_cast<std::uint64_t>(requested), drawn);
    if (!status)
      RaiseHostError(l, context, FirstStatusCode(status), FirstStatusMessage(status),
                     static_cast<std::uint32_t>(CurrentLine(l)));
    lua_pushnumber(l, static_cast<double>(drawn));
    MixSemantic(*context, "random", std::to_string(requested), ClampToI64(drawn));
    if (TracingEnabled())
    {
      std::string label = "random:";
      label += std::to_string(requested);
      TraceHost(label, ClampToI64(drawn));
    }
    return 1;
  }

  int OperationWait(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::WaitRequest, "wait");
    if (simulationContext == nullptr)
      RaiseHostError(l, context, "script.host_unavailable", "Logical wait is unavailable", 0);
    std::int64_t requested = 0;
    ReadIntegerArgument(l, context, 1, "wait", requested);
    const std::uint64_t maximumWait = std::min<std::uint64_t>(
      limits.maxWaitTicks, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
    if (requested < 0 || static_cast<std::uint64_t>(requested) > maximumWait)
    {
      RaiseHostError(l, context, "script.invalid_wait",
                     "Host wait requires a non-negative integer within the configured tick limit",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    if (requested == 0)
      return 0;
    if (l != context->thread || lua_isyieldable(l) == 0)
    {
      RaiseHostError(l, context, "script.invalid_yield", "Host wait must suspend the event entry execution thread",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    const Sim::Tick tick = simulationContext->TickIndex();
    const std::uint64_t delay = static_cast<std::uint64_t>(requested);
    if (delay > std::numeric_limits<Sim::Tick>::max() - tick)
    {
      RaiseHostError(l, context, "script.invalid_wait", "Host wait deadline overflows the logical clock",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    context->state = ContextState::Waiting;
    context->waitDeadline = tick + delay;
    context->waitRequested = true;
    MixSemantic(*context, "wait", "", static_cast<std::int64_t>(delay));
    if (TracingEnabled())
    {
      std::string label = "wait:";
      label += std::to_string(delay);
      TraceHost(label, ClampToI64(context->waitDeadline));
      simulationContext->Record(Sim::TraceEventKind::ContextWaiting, context->trigger,
                                ClampToI64(context->waitDeadline));
    }
    return lua_yield(l, 0);
  }

  int OperationEmit(Context* context, lua_State* l)
  {
    RequireCapability(l, context, Capability::EventEmit, "emit");
    if (simulationContext == nullptr)
      RaiseHostError(l, context, "script.host_unavailable", "Nested event emission is unavailable", 0);
    if (lua_type(l, 1) != LUA_TSTRING)
    {
      RaiseHostError(l, context, "script.invalid_argument", "Host operation 'emit' requires a trigger string",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    std::size_t length = 0;
    const char* raw = lua_tolstring(l, 1, &length);
    if (raw == nullptr)
      RaiseHostError(l, context, "script.invalid_argument", "Missing trigger argument",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    const std::string trigger(raw, length);
    const auto iterator = events.find(trigger);
    if (iterator == events.end())
    {
      RaiseHostError(l, context, "event.unknown_trigger", "Unknown event trigger '" + trigger + "'",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    const Content::EventDefinition& event = *iterator->second;
    if (static_cast<std::size_t>(context->nestingDepth) + 1u > limits.maxNestingDepth)
    {
      TraceBudget("nesting_depth", context->id);
      RaiseHostError(l, context, "script.nesting_budget_exhausted", "Nested event invocation depth is exhausted",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    if (contexts.size() >= limits.maxContexts)
      PruneTerminalContexts();
    if (contexts.size() >= limits.maxContexts)
    {
      TraceBudget("contexts", context->id);
      RaiseHostError(l, context, "script.context_limit_exceeded", "Execution context limit is exhausted",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    bool hasActor = false;
    Sim::EntityID actor;
    if (event.context == Content::EventContextKind::Actor)
    {
      if (!context->hasActor)
      {
        RaiseHostError(l, context, "event.actor_required",
                       "Actor-scoped event '" + event.trigger + "' requires an actor-scoped caller",
                       static_cast<std::uint32_t>(CurrentLine(l)));
      }
      if (simulation == nullptr || !simulation->Entities().IsAlive(context->actor))
      {
        RaiseHostError(l, context, "event.invalid_actor", "Caller actor is no longer live",
                       static_cast<std::uint32_t>(CurrentLine(l)));
      }
      hasActor = true;
      actor = context->actor;
    }
    ContextID nestedID = 0;
    try
    {
      QueueContext(event, hasActor, actor, context->nestingDepth + 1u, nestedID);
    }
    catch (const std::exception&)
    {
      RaiseHostError(l, context, "script.context_limit_exceeded", "Unable to create nested execution context",
                     static_cast<std::uint32_t>(CurrentLine(l)));
    }
    lua_pushnumber(l, static_cast<double>(nestedID));
    MixSemantic(*context, "emit", trigger, ClampToI64(nestedID));
    if (TracingEnabled())
    {
      std::string label = "emit:";
      label += trigger;
      TraceHost(label, ClampToI64(nestedID));
    }
    return 1;
  }
};

void EventRuntime::Impl::InterruptCallback(lua_State* l, int gc)
{
  if (gc >= 0)
    return;
  Impl* impl = static_cast<Impl*>(lua_callbacks(l)->userdata);
  if (impl == nullptr || impl->active == nullptr)
    return;
  Context& context = *impl->active;
  if (!context.abortCode.empty())
    luaL_error(l, "script execution aborted");
  ++context.stepsResume;
  ++context.safepointsTotal;
  if (context.stepsResume > static_cast<std::uint64_t>(impl->limits.maxSafepointsPerResume))
  {
    context.abortCode = "script.step_budget_exhausted";
    context.abortMessage = "Per-resume Luau safepoint budget is exhausted";
    context.abortLine = 0;
    luaL_error(l, "script step budget exhausted");
  }
  if (context.safepointsTotal > static_cast<std::uint64_t>(impl->limits.maxSafepointsTotal))
  {
    context.abortCode = "script.step_budget_exhausted";
    context.abortMessage = "Cumulative Luau safepoint budget is exhausted";
    context.abortLine = 0;
    luaL_error(l, "script step budget exhausted");
  }
}

int EventRuntime::Impl::HostTime(lua_State* l)
{
  return Guarded(l, &Impl::OperationTime);
}

int EventRuntime::Impl::HostCounter(lua_State* l)
{
  return Guarded(l, &Impl::OperationCounter);
}

int EventRuntime::Impl::HostFlag(lua_State* l)
{
  return Guarded(l, &Impl::OperationFlag);
}

int EventRuntime::Impl::HostSetCounter(lua_State* l)
{
  return Guarded(l, &Impl::OperationSetCounter);
}

int EventRuntime::Impl::HostSetFlag(lua_State* l)
{
  return Guarded(l, &Impl::OperationSetFlag);
}

int EventRuntime::Impl::HostActor(lua_State* l)
{
  return Guarded(l, &Impl::OperationActor);
}

int EventRuntime::Impl::HostRandom(lua_State* l)
{
  return Guarded(l, &Impl::OperationRandom);
}

int EventRuntime::Impl::HostWait(lua_State* l)
{
  return Guarded(l, &Impl::OperationWait);
}

int EventRuntime::Impl::HostEmit(lua_State* l)
{
  return Guarded(l, &Impl::OperationEmit);
}

int EventRuntime::Impl::HostFieldPlace(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldPlace);
}

int EventRuntime::Impl::HostFieldLeader(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldLeader);
}

int EventRuntime::Impl::HostFieldObjectSolid(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldObjectSolid);
}

int EventRuntime::Impl::HostFieldObjectPresent(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldObjectPresent);
}

int EventRuntime::Impl::HostFieldActorPresent(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldActorPresent);
}

int EventRuntime::Impl::HostFieldSetObjectSolid(lua_State* l)
{
  return Guarded(l, &Impl::OperationFieldSetObjectSolid);
}

int EventRuntime::Impl::HostPresentationEmit(lua_State* l)
{
  return Guarded(l, &Impl::OperationPresentationEmit);
}

/// @endcond
EventRuntime::EventRuntime(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

EventRuntime::~EventRuntime() = default;

Core::Status EventRuntime::Create(const Content::ResolvedContent& resolved, Sim::Simulation& simulation,
                                  const std::vector<Content::ScriptSource>& sources,
                                  const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                                  const HostCallbacks& callbacks, std::unique_ptr<EventRuntime>& out)
{
  if (callbacks.readCounter == nullptr || callbacks.readFlag == nullptr || callbacks.writeCounter == nullptr ||
      callbacks.writeFlag == nullptr || callbacks.actorInfo == nullptr)
  {
    return LuauValidationError("script.invalid_content", "Host callbacks must all be non-null");
  }
  const bool anyFieldCallbacks = callbacks.fieldPlace != nullptr || callbacks.fieldLeader != nullptr ||
                                 callbacks.fieldObjectSolid != nullptr || callbacks.fieldObjectPresent != nullptr ||
                                 callbacks.fieldActorPresent != nullptr || callbacks.fieldSetObjectSolid != nullptr;
  const bool allFieldCallbacks = callbacks.fieldPlace != nullptr && callbacks.fieldLeader != nullptr &&
                                 callbacks.fieldObjectSolid != nullptr && callbacks.fieldObjectPresent != nullptr &&
                                 callbacks.fieldActorPresent != nullptr && callbacks.fieldSetObjectSolid != nullptr;
  if (anyFieldCallbacks && !allFieldCallbacks)
    return LuauValidationError("script.invalid_content", "Field host callbacks must be complete");
  bool presentationRequested = false;
  for (const Content::ResolvedDefinition& resolvedDefinition : resolved.Definitions())
    if (const auto* script = std::get_if<Content::ScriptDefinition>(&resolvedDefinition.definition))
      for (const std::string& token : script->requestedCapabilities)
        if (token == "presentation.emit")
          presentationRequested = true;
  if (presentationRequested && callbacks.presentationEmit == nullptr)
    return LuauValidationError("script.invalid_content",
                               "Presentation host callback must be non-null when scripts request presentation.emit");
  auto impl = std::make_unique<Impl>();
  impl->resolved = &resolved;
  impl->simulation = &simulation;
  impl->host = callbacks;
  impl->limits = limits;

  std::map<std::string, const Content::EventDefinition*> eventDefs;
  std::set<Content::ContentID> referencedScripts;
  for (const Content::ResolvedDefinition& resolvedDefinition : resolved.Definitions())
  {
    if (const auto* event = std::get_if<Content::EventDefinition>(&resolvedDefinition.definition))
    {
      if (!eventDefs.emplace(event->trigger, event).second)
        return LuauValidationError("script.invalid_content", "Duplicate event trigger '" + event->trigger + "'");
      referencedScripts.insert(event->script.target);
    }
  }
  if (referencedScripts.size() > limits.maxSourceFiles)
    return LuauResourceError("script.source_limit_exceeded",
                             "Referenced script source count exceeds the configured limit");

  std::map<std::string, std::string_view> sourceTexts;
  for (const Content::ScriptSource& source : sources)
    if (!sourceTexts.emplace(source.path, std::string_view(source.text)).second)
      return LuauValidationError("script.invalid_content", "Duplicate script source path '" + source.path + "'");

  std::size_t totalCompiledBytes = 0;
  for (const Content::ContentID& scriptID : referencedScripts)
  {
    const Content::ContentDefinition* definition = resolved.Find(scriptID);
    if (definition == nullptr)
      return LuauValidationError("script.invalid_content", "Event references missing script definition");
    const auto* script = std::get_if<Content::ScriptDefinition>(definition);
    if (script == nullptr)
      return LuauValidationError("script.invalid_content", "Event script reference is not a script definition");
    if (script->hostAPIVersion < Content::MinScriptHostAPIVersion ||
        script->hostAPIVersion > Content::ScriptHostAPIVersion)
      return LuauValidationError("script.unsupported_host_api", "Script '" + scriptID.Canonical() +
                                                                  "' requires unsupported host API version " +
                                                                  std::to_string(script->hostAPIVersion));
    const Core::Status sourceStatus = Content::ValidateScriptSourcePath(script->source);
    if (!sourceStatus)
      return LuauValidationError("script.invalid_content", FirstStatusMessage(sourceStatus));
    const Core::Status entryStatus = Content::ValidateScriptEntry(script->entry);
    if (!entryStatus)
      return LuauValidationError("script.invalid_content", FirstStatusMessage(entryStatus));

    CapabilityMask requestedMask = 0;
    std::set<std::string> seenTokens;
    for (const std::string& token : script->requestedCapabilities)
    {
      const Core::Status tokenStatus = Content::ValidateCapabilityToken(token);
      if (!tokenStatus)
        return LuauValidationError("script.unknown_capability", "Script declares an invalid capability token");
      const std::optional<Capability> capability = CapabilityFromToken(token);
      if (!capability.has_value())
        return LuauValidationError("script.unknown_capability", "Script declares unknown capability '" + token + "'");
      if (!seenTokens.insert(token).second)
        return LuauValidationError("script.unknown_capability", "Script declares duplicate capability '" + token + "'");
      if (script->hostAPIVersion < 2u &&
          (*capability == Capability::FieldRead || *capability == Capability::FieldWrite))
        return LuauValidationError("script.invalid_content",
                                   "Script '" + scriptID.Canonical() +
                                     "' requests a field capability below host API version 2");
      if (script->hostAPIVersion < 3u && *capability == Capability::PresentationEmit)
        return LuauValidationError("script.invalid_content",
                                   "Script '" + scriptID.Canonical() +
                                     "' requests a presentation capability below host API version 3");
      if (script->hostAPIVersion < 4u && *capability == Capability::RulesHook)
        return LuauValidationError("script.invalid_content",
                                   "Script '" + scriptID.Canonical() +
                                     "' requests a rules capability below host API version 4");
      requestedMask |= CapabilityBit(*capability);
    }

    const auto sourceIterator = sourceTexts.find(script->source);
    if (sourceIterator == sourceTexts.end())
      return LuauValidationError("script.missing_source", "Source file '" + script->source +
                                                            "' is missing for script '" + scriptID.Canonical() + "'");
    const std::string_view source = sourceIterator->second;
    std::vector<char> bytecode;
    if (Core::Status status = CompileLuauSource(source, limits, bytecode); !status)
      return status;
    if (bytecode.size() > limits.maxCompiledBytes || totalCompiledBytes > limits.maxCompiledBytes - bytecode.size())
      return LuauResourceError("script.compiled_limit_exceeded",
                               "Compiled script artifacts exceed the configured limit");
    totalCompiledBytes += bytecode.size();
    Impl::CompiledScript entry;
    entry.scriptID = scriptID;
    entry.hostAPIVersion = script->hostAPIVersion;
    entry.sourcePath = script->source;
    entry.entry = script->entry;
    entry.chunkname = script->source;
    entry.requestedMask = requestedMask;
    entry.bytecode = std::move(bytecode);
    impl->compiled.emplace(scriptID, std::move(entry));
  }
  impl->events = std::move(eventDefs);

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
    impl->grants[grant.script] |= mask;
  }

  const Core::Status vmStatus = impl->InitializeVM();
  if (!vmStatus)
    return vmStatus;
  for (const auto& [id, script] : impl->compiled)
  {
    (void)id;
    const Core::Status probeStatus = impl->ProbeScript(script);
    if (!probeStatus)
      return probeStatus;
  }

  impl->lifetime = std::make_shared<Impl::Lifetime>();
  Impl* rawImpl = impl.get();
  const std::weak_ptr<Impl::Lifetime> weakLifetime = impl->lifetime;
  const Core::Status registration =
    simulation.RegisterSystem(Sim::SimulationPhase::Simulate, "campaign-event-execution",
                              [rawImpl, weakLifetime](Sim::SimulationContext& context)
                              {
                                if (weakLifetime.expired())
                                  return Core::Status::Ok();
                                return rawImpl->RunTick(context);
                              });
  if (!registration)
    return registration;
  out = std::unique_ptr<EventRuntime>(new EventRuntime(std::move(impl)));
  return Core::Status::Ok();
}

Core::Status EventRuntime::Submit(std::string_view trigger, std::optional<Sim::EntityID> actor, ContextID& out)
{
  if (impl_->simulation->IsStopped())
    return ScriptRefused("simulation.stopped", "Simulation is stopped");
  if (!impl_->simulation->IsInitialized())
    return ScriptRefused("simulation.not_initialized", "Simulation is not initialized");
  return impl_->EnqueueTrigger(trigger, actor.has_value(), actor.value_or(Sim::EntityID{}), 0, out);
}

Core::Status EventRuntime::Cancel(ContextID id)
{
  const auto iterator = impl_->contexts.find(id);
  if (iterator == impl_->contexts.end())
    return LuauValidationError("event.invalid_context", "Unknown execution context identity");
  Impl::Context& context = *iterator->second;
  if (context.state != ContextState::Queued && context.state != ContextState::Waiting &&
      context.state != ContextState::Running)
    return ScriptRefused("event.context_terminal", "Execution context is already terminal");
  context.state = ContextState::Cancelled;
  context.waitRequested = false;
  context.waitDeadline = 0;
  context.diagnosticCode = "event.cancelled";
  context.diagnosticMessage = "Execution context was cancelled by the host";
  impl_->ReleaseThread(context);
  impl_->RecordContextTerminal(context, Sim::TraceEventKind::EventCancelled, context.diagnosticCode);
  return Core::Status::Ok();
}

std::size_t EventRuntime::InvalidateActor(Sim::EntityID actor)
{
  std::size_t count = 0;
  for (const auto& [id, contextPtr] : impl_->contexts)
  {
    (void)id;
    Impl::Context& context = *contextPtr;
    if (!context.hasActor || !(context.actor == actor))
      continue;
    if (context.state != ContextState::Queued && context.state != ContextState::Waiting &&
        context.state != ContextState::Running)
      continue;
    impl_->InvalidateContext(context, "actor.invalidated", "Actor subject was destroyed");
    ++count;
  }
  return count;
}

std::size_t EventRuntime::InvalidateAll(std::string_view code, std::string_view message)
{
  std::size_t count = 0;
  for (const auto& [id, contextPtr] : impl_->contexts)
  {
    (void)id;
    Impl::Context& context = *contextPtr;
    if (context.state != ContextState::Queued && context.state != ContextState::Waiting &&
        context.state != ContextState::Running)
      continue;
    impl_->InvalidateContext(context, std::string(code), std::string(message));
    ++count;
  }
  return count;
}

std::vector<EventContextInfo> EventRuntime::Contexts() const
{
  std::vector<EventContextInfo> result;
  result.reserve(impl_->contexts.size());
  for (const auto& [id, contextPtr] : impl_->contexts)
    result.push_back(Impl::ContextInfo(id, *contextPtr));
  return result;
}

std::optional<EventContextInfo> EventRuntime::Context(ContextID id) const
{
  const auto iterator = impl_->contexts.find(id);
  if (iterator == impl_->contexts.end())
    return std::nullopt;
  return Impl::ContextInfo(id, *iterator->second);
}

Core::Status EventRuntime::CaptureSnapshot(EventRuntimeSnapshot& out) const
{
  EventRuntimeSnapshot snapshot;
  snapshot.nextContextID = impl_->nextContextID;
  const std::span<const Sim::EntityID> alive =
    impl_->simulation == nullptr ? std::span<const Sim::EntityID>{} : impl_->simulation->Entities().AliveEntities();
  for (const auto& [id, contextPtr] : impl_->contexts)
  {
    const Impl::Context& context = *contextPtr;
    const bool terminal = context.state == ContextState::Completed || context.state == ContextState::Failed ||
                          context.state == ContextState::Cancelled || context.state == ContextState::Invalidated;
    if (!terminal)
    {
      return Core::Status::Error(Core::ErrorCategory::Refused, "script.active_contexts",
                                 "Event context " + std::to_string(id) + " is in non-terminal state '" +
                                   ToString(context.state) + "' and cannot be persisted");
    }
    EventContextSnapshot entry;
    entry.id = id;
    entry.state = context.state;
    entry.eventID = context.eventID;
    entry.scriptID = context.scriptID;
    entry.trigger = context.trigger;
    entry.hasActor = context.hasActor;
    if (context.hasActor)
    {
      for (std::size_t index = 0; index < alive.size(); ++index)
      {
        if (alive[index] == context.actor)
        {
          entry.actorRecordIndex = static_cast<std::uint64_t>(index);
          break;
        }
      }
    }
    entry.createdTick = context.createdTick;
    entry.waitDeadline = context.waitDeadline;
    entry.nestingDepth = context.nestingDepth;
    entry.capabilities = context.capabilities;
    entry.resumes = context.resumes;
    entry.safepointsTotal = context.safepointsTotal;
    entry.hostCalls = context.hostCalls;
    entry.diagnosticCode = context.diagnosticCode;
    entry.diagnosticMessage = context.diagnosticMessage;
    entry.diagnosticLine = context.diagnosticLine;
    entry.ledgerHash = context.ledgerHash.Value();
    snapshot.contexts.push_back(std::move(entry));
  }
  out = std::move(snapshot);
  return Core::Status::Ok();
}

Core::Status EventRuntime::ValidateSnapshot(const EventRuntimeSnapshot& snapshot, std::size_t entityRecordCount) const
{
  if (snapshot.nextContextID == 0u)
    return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                               "Event snapshot next context identity must be nonzero");
  if (snapshot.contexts.size() > impl_->limits.maxContexts)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "event.context_limit_exceeded",
                               "Event snapshot context count exceeds configured limit");
  ContextID previous = 0;
  for (const EventContextSnapshot& entry : snapshot.contexts)
  {
    if (entry.id == 0u || entry.id >= snapshot.nextContextID || (previous != 0u && entry.id <= previous))
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot context identities are invalid or out of order");
    previous = entry.id;
    const bool terminal = entry.state == ContextState::Completed || entry.state == ContextState::Failed ||
                          entry.state == ContextState::Cancelled || entry.state == ContextState::Invalidated;
    if (!terminal)
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot includes a non-terminal context");
    if (!entry.eventID.Valid() || !entry.scriptID.Valid())
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot context has invalid event or script identity");
    const Content::ContentDefinition* eventDefinition =
      impl_->resolved == nullptr ? nullptr : impl_->resolved->Find(entry.eventID);
    if (eventDefinition == nullptr || std::get_if<Content::EventDefinition>(eventDefinition) == nullptr ||
        impl_->compiled.find(entry.scriptID) == impl_->compiled.end())
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot references unavailable event or script definitions");
    if (entry.hasActor)
    {
      if (!entry.actorRecordIndex.has_value() || *entry.actorRecordIndex >= entityRecordCount)
        return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                   "Event snapshot actor ordinal is outside restored entity records");
    }
    else if (entry.actorRecordIndex.has_value())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot has an actor ordinal without an actor subject");
    }
    if (entry.trigger.empty() || entry.trigger.size() > impl_->limits.maxDiagnosticLength ||
        entry.diagnosticCode.size() > impl_->limits.maxDiagnosticLength ||
        entry.diagnosticMessage.size() > impl_->limits.maxDiagnosticLength || entry.waitDeadline > entry.createdTick)
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot contains oversized or malformed context metadata");
  }
  return Core::Status::Ok();
}

Core::Status EventRuntime::RestoreSnapshot(const EventRuntimeSnapshot& snapshot, std::size_t entityRecordCount)
{
  if (Core::Status status = ValidateSnapshot(snapshot, entityRecordCount); !status)
    return status;
  std::map<ContextID, std::unique_ptr<Impl::Context>> restored;
  const std::span<const Sim::EntityID> alive =
    impl_->simulation == nullptr ? std::span<const Sim::EntityID>{} : impl_->simulation->Entities().AliveEntities();
  if (alive.size() != entityRecordCount)
    return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                               "Restored entity count does not match the event snapshot expectation");
  for (const EventContextSnapshot& entry : snapshot.contexts)
  {
    auto context = std::make_unique<Impl::Context>();
    context->owner = impl_.get();
    context->id = entry.id;
    context->state = entry.state;
    context->eventID = entry.eventID;
    context->scriptID = entry.scriptID;
    context->trigger = entry.trigger;
    const auto compiledIterator = impl_->compiled.find(entry.scriptID);
    if (compiledIterator == impl_->compiled.end())
      return Core::Status::Error(Core::ErrorCategory::Validation, "event.invalid_snapshot",
                                 "Event snapshot references an unavailable compiled script");
    context->compiled = &compiledIterator->second;
    context->hasActor = entry.hasActor;
    if (entry.hasActor && entry.actorRecordIndex.has_value())
      context->actor = alive[static_cast<std::size_t>(*entry.actorRecordIndex)];
    context->createdTick = entry.createdTick;
    context->waitDeadline = entry.waitDeadline;
    context->nestingDepth = entry.nestingDepth;
    context->capabilities = entry.capabilities;
    context->resumes = entry.resumes;
    context->safepointsTotal = entry.safepointsTotal;
    context->hostCalls = entry.hostCalls;
    context->diagnosticCode = entry.diagnosticCode;
    context->diagnosticMessage = entry.diagnosticMessage;
    context->diagnosticLine = entry.diagnosticLine;
    context->ledgerHash.RestoreValue(entry.ledgerHash);
    restored.emplace(entry.id, std::move(context));
  }
  impl_->contexts = std::move(restored);
  impl_->nextContextID = snapshot.nextContextID;
  impl_->active = nullptr;
  return Core::Status::Ok();
}

void EventRuntime::AppendSemanticText(std::string& out) const
{
  out += "ct-execution-v1\n";
  out += "next_context_id=";
  out += std::to_string(impl_->nextContextID);
  out += '\n';
  for (const auto& [id, contextPtr] : impl_->contexts)
  {
    (void)id;
    impl_->AppendContextText(out, *contextPtr);
  }
}

const ExecutionLimits& EventRuntime::Limits() const noexcept
{
  return impl_->limits;
}

std::size_t EventRuntime::CompiledScriptCount() const noexcept
{
  return impl_->compiled.size();
}

std::size_t EventRuntime::VMMemoryBytes() const noexcept
{
  return impl_->alloc.bytes;
}

std::size_t EventRuntime::VMPeakMemoryBytes() const noexcept
{
  return impl_->alloc.peak;
}

} // namespace CT::Scripting
