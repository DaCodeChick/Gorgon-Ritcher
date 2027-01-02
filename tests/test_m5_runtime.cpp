#include "test_m3_common.hpp"

#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/scripting/event_runtime.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using CT::Content::ContentFamily;
using CT::Content::ContentID;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::ContentReference;
using CT::Content::EventContextKind;
using CT::Content::EventDefinition;
using CT::Content::PackageCatalog;
using CT::Content::ResolvedContent;
using CT::Content::ScriptDefinition;
using CT::Content::ScriptSource;
using CT::Core::ErrorCategory;
using CT::Core::Status;
using CT::Scripting::Capability;
using CT::Scripting::CapabilityGrant;
using CT::Scripting::ContextID;
using CT::Scripting::ContextState;
using CT::Scripting::EventContextInfo;
using CT::Scripting::EventRuntime;
using CT::Scripting::ExecutionLimits;
using CT::Scripting::HostCallbacks;
using CT::Sim::EntityID;
using CT::Sim::EntityPayload;
using CT::Sim::Simulation;
using CT::Sim::TraceEvent;
using CT::Sim::TraceEventKind;

constexpr std::string_view Counter = "test.m5:campaign.counter/supplies";
constexpr std::string_view Flag = "test.m5:campaign.flag/marker";
constexpr std::string_view SecondFlag = "test.m5:campaign.flag/second";

ContentID ID(std::string_view text)
{
  ContentID value;
  const Status status = ContentID::Parse(text, value);
  if (!status)
    std::abort();
  return value;
}

struct ScriptSpec final
{
  std::string name{};
  std::string entry{"entry"};
  std::string sourcePath{};
  std::string source{};
  std::vector<std::string> capabilities{};
  std::uint32_t hostAPI{CT::Content::ScriptHostAPIVersion};
};

struct EventSpec final
{
  std::string name{};
  std::string trigger{};
  std::string script{};
  bool actor{false};
};

struct Fixture final
{
  std::shared_ptr<const ResolvedContent> content{};
  std::vector<ScriptSource> sources{};
};

Fixture MakeFixture(const std::vector<ScriptSpec>& scripts, const std::vector<EventSpec>& events)
{
  Fixture fixture;
  ContentPackage package;
  Status status = CT::Content::ParsePackageID("m5_runtime_fixture", package.id);
  if (!status)
    std::abort();
  status = CT::Content::PackageVersion::Parse("1.0.0", package.version);
  if (!status)
    std::abort();
  status = CT::Content::ParseContributorID("m5_runtime_author", package.contributor);
  if (!status)
    std::abort();
  CT::Content::ContentNamespace nameSpace;
  status = CT::Content::ParseContentNamespace("test.m5", nameSpace);
  if (!status)
    std::abort();
  package.ownedNamespaces.push_back(nameSpace);
  ContentFamily scriptFamily;
  status = CT::Content::ParseContentFamily(CT::Content::ScriptDefinitionFamily, scriptFamily);
  if (!status)
    std::abort();

  for (const ScriptSpec& spec : scripts)
  {
    ScriptDefinition definition;
    definition.id = ID("test.m5:script.definition/" + spec.name);
    definition.label = "Script " + spec.name;
    definition.description = "";
    definition.source = spec.sourcePath.empty() ? "scripts/" + spec.name + ".luau" : spec.sourcePath;
    definition.entry = spec.entry;
    definition.hostAPIVersion = spec.hostAPI;
    definition.requestedCapabilities = spec.capabilities;
    package.definitions.emplace_back(definition);
    ScriptSource source;
    source.path = definition.source;
    source.text = spec.source;
    fixture.sources.push_back(std::move(source));
  }

  for (const EventSpec& spec : events)
  {
    EventDefinition definition;
    definition.id = ID("test.m5:event.definition/" + spec.name);
    definition.label = "Event " + spec.name;
    definition.description = "";
    definition.trigger = spec.trigger;
    definition.context = spec.actor ? EventContextKind::Actor : EventContextKind::Campaign;
    definition.script = ContentReference{scriptFamily, ID("test.m5:script.definition/" + spec.script)};
    package.definitions.emplace_back(definition);
  }

  PackageCatalog catalog;
  status = catalog.Add(package);
  if (!status)
  {
    std::cerr << "fixture package error: " << status.Diagnostics().front().code << ": "
              << status.Diagnostics().front().message << '\n';
    std::abort();
  }
  ContentProfile profile;
  profile.name = "m5_runtime_profile";
  profile.packages.push_back(package.id);
  status = CT::Content::ResolveContent(catalog, profile, fixture.content);
  if (!status)
  {
    std::cerr << "fixture resolve error: " << status.Diagnostics().front().code << ": "
              << status.Diagnostics().front().message << '\n';
    std::abort();
  }
  return fixture;
}

struct HostStore final
{
  std::map<ContentID, std::int64_t> counters{};
  std::map<ContentID, bool> flags{};
  Simulation* simulation{nullptr};
  bool throwOnReadCounter{false};
};

Status StoreReadCounter(void* context, const ContentID& counterID, std::int64_t& out)
{
  HostStore* store = static_cast<HostStore*>(context);
  if (store->throwOnReadCounter)
    throw std::runtime_error("host callback failure");
  const auto iterator = store->counters.find(counterID);
  if (iterator == store->counters.end())
    return Status::Error(ErrorCategory::Validation, "campaign.unknown_counter", "Counter is unknown");
  out = iterator->second;
  return Status::Ok();
}

Status StoreReadFlag(void* context, const ContentID& flagID, bool& out)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->flags.find(flagID);
  if (iterator == store->flags.end())
    return Status::Error(ErrorCategory::Validation, "campaign.unknown_flag", "Flag is unknown");
  out = iterator->second;
  return Status::Ok();
}

Status StoreWriteCounter(void* context, const ContentID& counterID, std::int64_t value)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->counters.find(counterID);
  if (iterator == store->counters.end())
    return Status::Error(ErrorCategory::Validation, "campaign.unknown_counter", "Counter is unknown");
  if (value < -1000000000 || value > 1000000000)
    return Status::Error(ErrorCategory::Validation, "campaign.counter_out_of_range", "Counter value is out of range");
  iterator->second = value;
  return Status::Ok();
}

Status StoreWriteFlag(void* context, const ContentID& flagID, bool value)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->flags.find(flagID);
  if (iterator == store->flags.end())
    return Status::Error(ErrorCategory::Validation, "campaign.unknown_flag", "Flag is unknown");
  iterator->second = value;
  return Status::Ok();
}

Status StoreActorInfo(void* context, EntityID actor, EntityPayload& payload, bool& hasPayload)
{
  HostStore* store = static_cast<HostStore*>(context);
  if (store->simulation == nullptr || !store->simulation->Entities().IsAlive(actor))
    return Status::Error(ErrorCategory::Validation, "actor.invalidated", "Actor handle is not live");
  hasPayload = false;
  if (!store->simulation->Entities().HasPayload(actor))
    return Status::Ok();
  const Status status = store->simulation->Entities().GetPayload(actor, payload);
  if (!status)
    return status;
  hasPayload = true;
  return Status::Ok();
}

HostCallbacks CallbacksFor(HostStore& store)
{
  HostCallbacks callbacks;
  callbacks.context = &store;
  callbacks.readCounter = &StoreReadCounter;
  callbacks.readFlag = &StoreReadFlag;
  callbacks.writeCounter = &StoreWriteCounter;
  callbacks.writeFlag = &StoreWriteFlag;
  callbacks.actorInfo = &StoreActorInfo;
  return callbacks;
}

CapabilityGrant Grant(std::string_view scriptName, std::initializer_list<const char*> capabilities)
{
  CapabilityGrant result;
  result.script = ID("test.m5:script.definition/" + std::string(scriptName));
  for (const char* capability : capabilities)
    result.capabilities.emplace_back(capability);
  return result;
}

bool ReportFailure(const char* stage, const Status& status)
{
  if (status)
    return true;
  std::cerr << "FAIL " << stage << ": " << status.Diagnostics().front().code << ": "
            << status.Diagnostics().front().message << '\n';
  return false;
}

bool StartScenario(const Fixture& fixture, Simulation& simulation, HostStore& store,
                   const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                   std::unique_ptr<EventRuntime>& runtime, bool traceEnabled = false)
{
  store.simulation = &simulation;
  if (traceEnabled)
  {
    if (!ReportFailure("configure_trace", simulation.ConfigureTrace(CT::Sim::TraceOptions{true, 4096})))
      return false;
  }
  if (!ReportFailure("add_rng_stream", simulation.AddRNGStream("campaign", 12345)))
    return false;
  HostCallbacks callbacks = CallbacksFor(store);
  if (!ReportFailure("EventRuntime::create", EventRuntime::Create(*fixture.content, simulation, fixture.sources, grants,
                                                                  limits, callbacks, runtime)))
    return false;
  if (runtime == nullptr)
    return false;
  if (!ReportFailure("initialize", simulation.Initialize(fixture.content, 0)))
    return false;
  return true;
}

std::optional<EventContextInfo> InfoFor(const EventRuntime& runtime, ContextID contextID)
{
  return runtime.Context(contextID);
}

bool TraceContains(const Simulation& simulation, TraceEventKind kind, std::string_view label)
{
  for (const TraceEvent& event : simulation.Trace())
    if (event.kind == kind && event.label == label)
      return true;
  return false;
}

bool TestCreationValidationAndCompileErrors()
{
  const Fixture valid = MakeFixture({ScriptSpec{"ok",
                                                "entry",
                                                "",
                                                R"LUAU(function entry()
end
)LUAU",
                                                {},
                                                CT::Content::ScriptHostAPIVersion}},
                                    {EventSpec{"go", "go", "ok", false}});
  Simulation simulation;
  HostStore store;
  std::unique_ptr<EventRuntime> runtime;
  HostCallbacks callbacks = CallbacksFor(store);
  TEST_OK(EventRuntime::Create(*valid.content, simulation, valid.sources, {}, ExecutionLimits{}, callbacks, runtime));
  TEST_CHECK(runtime != nullptr);
  TEST_CHECK(runtime->CompiledScriptCount() == 1u);
  TEST_CHECK(runtime->VMMemoryBytes() > 0u);
  TEST_CHECK(runtime->VMPeakMemoryBytes() >= runtime->VMMemoryBytes());
  TEST_CHECK(simulation.RegisteredSystemCount() == 1u);
  TEST_CHECK(runtime->Contexts().empty());
  EventRuntime* const original = runtime.get();
  {
    EventRuntime* unchanged = runtime.get();
    std::vector<ScriptSource> missing;
    TEST_ERROR(EventRuntime::Create(*valid.content, simulation, missing, {}, ExecutionLimits{}, callbacks, runtime),
               ErrorCategory::Validation, "script.missing_source");
    TEST_CHECK(runtime.get() == unchanged);
    (void)original;
  }

  const Fixture syntaxError = MakeFixture({ScriptSpec{"broken",
                                                      "entry",
                                                      "",
                                                      R"LUAU(function entry( end
)LUAU",
                                                      {},
                                                      CT::Content::ScriptHostAPIVersion}},
                                          {EventSpec{"go", "go", "broken", false}});
  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.maxDiagnosticLength = 24;
    const Status failed =
      EventRuntime::Create(*syntaxError.content, fresh, syntaxError.sources, {}, limits, callbacks, runtime);
    TEST_ERROR(failed, ErrorCategory::Validation, "script.compile_failed");
    TEST_CHECK(failed.Diagnostics().front().message.size() <= limits.maxDiagnosticLength);
  }

  const Fixture missingEntry = MakeFixture({ScriptSpec{"badentry",
                                                       "entry",
                                                       "",
                                                       R"LUAU(function other()
end
)LUAU",
                                                       {},
                                                       CT::Content::ScriptHostAPIVersion}},
                                           {EventSpec{"go", "go", "badentry", false}});
  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.maxDiagnosticLength = 24;
    const Status status =
      EventRuntime::Create(*missingEntry.content, fresh, missingEntry.sources, {}, limits, callbacks, runtime);
    TEST_ERROR(status, ErrorCategory::Validation, "script.invalid_entry");
  }

  const Fixture topError = MakeFixture({ScriptSpec{"top",
                                                   "entry",
                                                   "",
                                                   R"LUAU(error("boot failure")
function entry()
end
)LUAU",
                                                   {},
                                                   CT::Content::ScriptHostAPIVersion}},
                                       {EventSpec{"go", "go", "top", false}});
  {
    Simulation fresh;
    TEST_ERROR(
      EventRuntime::Create(*topError.content, fresh, topError.sources, {}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::Validation, "script.load_failed");
  }

  const Fixture topHost = MakeFixture({ScriptSpec{"tophost",
                                                  "entry",
                                                  "",
                                                  R"LUAU(local _ = host.time()
function entry()
end
)LUAU",
                                                  {"time.read"},
                                                  CT::Content::ScriptHostAPIVersion}},
                                      {EventSpec{"go", "go", "tophost", false}});
  {
    Simulation fresh;
    const std::vector<CapabilityGrant> grants = {Grant("tophost", {"time.read"})};
    TEST_ERROR(
      EventRuntime::Create(*topHost.content, fresh, topHost.sources, grants, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::Validation, "script.host_unavailable");
  }

  const Fixture unknownCapability = MakeFixture({ScriptSpec{"unknowncap",
                                                            "entry",
                                                            "",
                                                            R"LUAU(function entry()
end
)LUAU",
                                                            {"magic.read"},
                                                            CT::Content::ScriptHostAPIVersion}},
                                                {EventSpec{"go", "go", "unknowncap", false}});
  {
    Simulation fresh;
    TEST_ERROR(EventRuntime::Create(*unknownCapability.content, fresh, unknownCapability.sources, {}, ExecutionLimits{},
                                    callbacks, runtime),
               ErrorCategory::Validation, "script.unknown_capability");
    CapabilityGrant badGrant;
    badGrant.script = ID("test.m5:campaign.counter/supplies");
    badGrant.capabilities = {"state.read"};
    TEST_ERROR(
      EventRuntime::Create(*valid.content, fresh, valid.sources, {badGrant}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::Validation, "script.invalid_grant");
    CapabilityGrant badToken = Grant("ok", {"magic.read"});
    TEST_ERROR(
      EventRuntime::Create(*valid.content, fresh, valid.sources, {badToken}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::Validation, "script.invalid_grant");
  }

  {
    Simulation fresh;
    HostCallbacks empty;
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, valid.sources, {}, ExecutionLimits{}, empty, runtime),
               ErrorCategory::Validation, "script.invalid_content");
  }

  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.maxSourceBytes = 5;
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::ResourceExhausted, "script.source_limit_exceeded");
    limits = ExecutionLimits{};
    limits.maxSourceFiles = 0;
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::ResourceExhausted, "script.source_limit_exceeded");
    limits = ExecutionLimits{};
    limits.maxCompiledBytes = 1;
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::ResourceExhausted, "script.compiled_limit_exceeded");
    limits = ExecutionLimits{};
    limits.maxMemoryBytes = 256;
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::ResourceExhausted, "script.memory_budget_exhausted");
  }

  {
    Simulation fresh;
    std::vector<ScriptSource> duplicate = valid.sources;
    duplicate.push_back(valid.sources.front());
    TEST_ERROR(EventRuntime::Create(*valid.content, fresh, duplicate, {}, ExecutionLimits{}, callbacks, runtime),
               ErrorCategory::Validation, "script.invalid_content");
  }
  return true;
}

bool TestExecutionWaitCapabilitiesAndActor()
{
  const Fixture fixture = MakeFixture(
    {ScriptSpec{"waiter",
                "entry",
                "",
                R"LUAU(local counter_id = "test.m5:campaign.counter/supplies"
local flag_id = "test.m5:campaign.flag/marker"
function entry()
  local actor = host.actor()
  local started = host.time()
  host.wait(2)
  local resumed = host.time()
  local before = host.counter(counter_id)
  local draw = host.random(5)
  host.set_counter(counter_id, actor.value + before + draw)
  host.set_flag(flag_id, actor.tag == 9 and resumed == started + 2)
  host.wait(0)
end
)LUAU",
                {"state.read", "state.write", "actor.inspect", "rng.draw", "wait.request", "time.read"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"zero",
                "entry",
                "",
                R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.wait(0)
  host.set_flag(flag_id, true)
end
)LUAU",
                {"state.write", "wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"neg",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(-1)
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"frac",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(1.5)
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"huge",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(4)
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"inner",
                "entry",
                "",
                R"LUAU(function entry()
  local co = coroutine.create(function() host.wait(1) end)
  local ok = coroutine.resume(co)
  if ok then error("inner wait did not abort") end
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion}},
    {EventSpec{"go_actor", "go_actor", "waiter", true}, EventSpec{"go_campaign", "go_campaign", "waiter", false},
     EventSpec{"zero_wait", "zero_wait", "zero", false}, EventSpec{"neg_wait", "neg_wait", "neg", false},
     EventSpec{"frac_wait", "frac_wait", "frac", false}, EventSpec{"huge_wait", "huge_wait", "huge", false},
     EventSpec{"inner_wait", "inner_wait", "inner", false}});
  Simulation simulation;
  HostStore store;
  store.counters[ID(Counter)] = 7;
  store.flags[ID(Flag)] = false;
  const std::vector<CapabilityGrant> grants = {
    Grant("waiter", {"state.read", "state.write", "actor.inspect", "rng.draw", "wait.request", "time.read"}),
    Grant("zero", {"state.write", "wait.request"}),
    Grant("neg", {"wait.request"}),
    Grant("frac", {"wait.request"}),
    Grant("huge", {"wait.request"}),
    Grant("inner", {"wait.request"})};
  ExecutionLimits limits;
  limits.maxWaitTicks = 3;
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(StartScenario(fixture, simulation, store, grants, limits, runtime, true));

  EntityID actor;
  TEST_OK(simulation.CreateEntity(actor));
  TEST_OK(simulation.SetEntityPayload(actor, EntityPayload{9, 90}));
  ContextID actorContext = 0;
  TEST_ERROR(runtime->Submit("go_actor", std::nullopt, actorContext), ErrorCategory::Refused, "event.actor_required");
  TEST_ERROR(runtime->Submit("go_campaign", actor, actorContext), ErrorCategory::Refused, "event.actor_not_allowed");
  TEST_ERROR(runtime->Submit("missing", std::nullopt, actorContext), ErrorCategory::Refused, "event.unknown_trigger");

  CT::Sim::EntityStore foreignStore;
  EntityID foreignActor;
  TEST_OK(foreignStore.Create(foreignActor));
  TEST_ERROR(runtime->Submit("go_actor", foreignActor, actorContext), ErrorCategory::Validation, "event.invalid_actor");

  TEST_OK(runtime->Submit("go_actor", actor, actorContext));
  TEST_CHECK(actorContext == 1u);
  TEST_OK(simulation.AdvanceTick());
  const std::optional<EventContextInfo> waiting = InfoFor(*runtime, actorContext);
  TEST_CHECK(waiting.has_value());
  TEST_CHECK(waiting->state == ContextState::Waiting);
  TEST_CHECK(waiting->waitDeadline == 2u);
  TEST_CHECK(waiting->resumes == 1u);
  TEST_CHECK(waiting->createdTick == 0u);
  TEST_CHECK(waiting->hasActor);
  TEST_CHECK(waiting->actor == actor);
  TEST_CHECK(waiting->trigger == "go_actor");
  TEST_CHECK(waiting->sourcePath == "scripts/waiter.luau");
  TEST_CHECK(waiting->entry == "entry");
  TEST_CHECK(waiting->nestingDepth == 0u);
  TEST_CHECK(waiting->capabilities == 63u);
  TEST_CHECK(waiting->safepointsTotal > 0u);
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, actorContext)->state == ContextState::Waiting);
  TEST_OK(simulation.AdvanceTick());
  const std::optional<EventContextInfo> completed = InfoFor(*runtime, actorContext);
  TEST_CHECK(completed.has_value());
  TEST_CHECK(completed->state == ContextState::Completed);
  TEST_CHECK(completed->resumes == 2u);
  TEST_CHECK(completed->waitDeadline == 0u);
  TEST_CHECK(completed->hostCalls == 9u);
  TEST_CHECK(completed->diagnosticCode.empty());
  TEST_CHECK(store.flags[ID(Flag)]);
  TEST_CHECK(store.counters[ID(Counter)] >= 97 && store.counters[ID(Counter)] <= 101);
  TEST_CHECK(simulation.CurrentTick() == 3u);
  TEST_CHECK(TraceContains(simulation, TraceEventKind::ContextWaiting, "go_actor"));
  TEST_CHECK(TraceContains(simulation, TraceEventKind::ContextResumed, "go_actor"));
  TEST_CHECK(TraceContains(simulation, TraceEventKind::EventCompleted, "go_actor"));
  TEST_CHECK(TraceContains(simulation, TraceEventKind::HostOperation, "counter:test.m5:campaign.counter/supplies"));

  store.flags[ID(Flag)] = false;
  ContextID zeroContext = 0;
  TEST_OK(runtime->Submit("zero_wait", std::nullopt, zeroContext));
  TEST_OK(simulation.AdvanceTick());
  const std::optional<EventContextInfo> zeroDone = InfoFor(*runtime, zeroContext);
  TEST_CHECK(zeroDone.has_value());
  TEST_CHECK(zeroDone->state == ContextState::Completed);
  TEST_CHECK(zeroDone->resumes == 1u);
  TEST_CHECK(store.flags[ID(Flag)]);

  ContextID negContext = 0;
  ContextID fracContext = 0;
  ContextID hugeContext = 0;
  ContextID innerContext = 0;
  TEST_OK(runtime->Submit("neg_wait", std::nullopt, negContext));
  TEST_OK(runtime->Submit("frac_wait", std::nullopt, fracContext));
  TEST_OK(runtime->Submit("huge_wait", std::nullopt, hugeContext));
  TEST_OK(runtime->Submit("inner_wait", std::nullopt, innerContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, negContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, negContext)->diagnosticCode == "script.invalid_wait");
  TEST_CHECK(InfoFor(*runtime, fracContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, fracContext)->diagnosticCode == "script.invalid_argument");
  TEST_CHECK(InfoFor(*runtime, hugeContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, hugeContext)->diagnosticCode == "script.invalid_wait");
  TEST_CHECK(InfoFor(*runtime, innerContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, innerContext)->diagnosticCode == "script.invalid_yield");
  TEST_CHECK(InfoFor(*runtime, innerContext)->diagnosticLine > 0u);
  TEST_CHECK(InfoFor(*runtime, actorContext)->state == ContextState::Completed);
  return true;
}

bool TestSchedulingFairnessAndNesting()
{
  const Fixture scheduling =
    MakeFixture({ScriptSpec{"wait2",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.wait(2)
end
)LUAU",
                            {"wait.request"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"simple",
                            "entry",
                            "",
                            R"LUAU(function entry()
end
)LUAU",
                            {},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"wait_ev", "wait_ev", "wait2", false}, EventSpec{"simple", "simple", "simple", false},
                 EventSpec{"simple_c", "simple_c", "simple", false}});
  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {Grant("wait2", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(scheduling, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextID waitContext = 0;
    ContextID simpleContext = 0;
    TEST_OK(runtime->Submit("wait_ev", std::nullopt, waitContext));
    TEST_OK(runtime->Submit("simple", std::nullopt, simpleContext));
    TEST_OK(simulation.AdvanceTick());
    std::vector<std::string> resumedLabels;
    for (const TraceEvent& event : simulation.Trace())
      if (event.kind == TraceEventKind::ContextResumed)
        resumedLabels.push_back(event.label);
    TEST_CHECK(resumedLabels.size() == 2u);
    TEST_CHECK(resumedLabels[0] == "wait_ev");
    TEST_CHECK(resumedLabels[1] == "simple");
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, waitContext)->state == ContextState::Waiting);
    TEST_OK(simulation.ClearTrace());
    ContextID thirdContext = 0;
    TEST_OK(runtime->Submit("simple_c", std::nullopt, thirdContext));
    TEST_OK(simulation.AdvanceTick());
    resumedLabels.clear();
    for (const TraceEvent& event : simulation.Trace())
      if (event.kind == TraceEventKind::ContextResumed)
        resumedLabels.push_back(event.label);
    TEST_CHECK(resumedLabels.size() == 2u);
    TEST_CHECK(resumedLabels[0] == "simple_c");
    TEST_CHECK(resumedLabels[1] == "wait_ev");
    TEST_CHECK(InfoFor(*runtime, waitContext)->state == ContextState::Completed);
    TEST_CHECK(InfoFor(*runtime, waitContext)->resumes == 2u);
  }

  {
    const Fixture marker = MakeFixture({ScriptSpec{"marker",
                                                   "entry",
                                                   "",
                                                   R"LUAU(function entry()
end
)LUAU",
                                                   {},
                                                   CT::Content::ScriptHostAPIVersion}},
                                       {EventSpec{"mark", "mark", "marker", false}});
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxResumesPerTick = 1;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(marker, simulation, store, {}, limits, runtime, true));
    ContextID first = 0;
    ContextID second = 0;
    ContextID third = 0;
    TEST_OK(runtime->Submit("mark", std::nullopt, first));
    TEST_OK(runtime->Submit("mark", std::nullopt, second));
    TEST_OK(runtime->Submit("mark", std::nullopt, third));
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, first)->state == ContextState::Completed);
    TEST_CHECK(InfoFor(*runtime, second)->state == ContextState::Queued);
    TEST_CHECK(InfoFor(*runtime, third)->state == ContextState::Queued);
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, second)->state == ContextState::Completed);
    TEST_CHECK(InfoFor(*runtime, third)->state == ContextState::Queued);
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, third)->state == ContextState::Completed);
  }

  const Fixture nested =
    MakeFixture({ScriptSpec{"parent",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.emit("child")
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"event.emit", "state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"child",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/second"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"child_wait",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.wait(1)
end
)LUAU",
                            {"wait.request"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"parent_actor",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.emit("actor_child")
end
)LUAU",
                            {"event.emit"},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"parent", "parent", "parent", false}, EventSpec{"child", "child", "child", false},
                 EventSpec{"actor_child", "actor_child", "child_wait", true},
                 EventSpec{"parent_actor", "parent_actor", "parent_actor", false}});
  {
    Simulation simulation;
    HostStore store;
    store.flags[ID(Flag)] = false;
    store.flags[ID(SecondFlag)] = false;
    const std::vector<CapabilityGrant> grants = {Grant("parent", {"event.emit", "state.write"}),
                                                 Grant("child", {"state.write"}), Grant("child_wait", {"wait.request"}),
                                                 Grant("parent_actor", {"event.emit"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(nested, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextID parentContext = 0;
    TEST_OK(runtime->Submit("parent", std::nullopt, parentContext));
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, parentContext)->state == ContextState::Completed);
    TEST_CHECK(store.flags[ID(Flag)]);
    TEST_CHECK(store.flags[ID(SecondFlag)]);
    TEST_CHECK(runtime->Contexts().size() == 2u);
    const EventContextInfo childInfo = runtime->Contexts()[1];
    TEST_CHECK(childInfo.trigger == "child");
    TEST_CHECK(childInfo.nestingDepth == 1u);
    TEST_CHECK(childInfo.createdTick == 0u);
    TEST_CHECK(childInfo.state == ContextState::Completed);
    TEST_CHECK(TraceContains(simulation, TraceEventKind::InvocationQueued, "child"));
  }

  const Fixture chain = MakeFixture({ScriptSpec{"parent",
                                                "entry",
                                                "",
                                                R"LUAU(function entry()
  host.emit("child_chain")
end
)LUAU",
                                                {"event.emit"},
                                                CT::Content::ScriptHostAPIVersion},
                                     ScriptSpec{"child",
                                                "entry",
                                                "",
                                                R"LUAU(function entry()
  host.emit("grandchild")
end
)LUAU",
                                                {"event.emit"},
                                                CT::Content::ScriptHostAPIVersion},
                                     ScriptSpec{"grandchild",
                                                "entry",
                                                "",
                                                R"LUAU(function entry()
end
)LUAU",
                                                {},
                                                CT::Content::ScriptHostAPIVersion}},
                                    {EventSpec{"chain_parent", "chain_parent", "parent", false},
                                     EventSpec{"chain_child", "child_chain", "child", false},
                                     EventSpec{"chain_grandchild", "grandchild", "grandchild", false}});
  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {Grant("parent", {"event.emit"}), Grant("child", {"event.emit"})};
    ExecutionLimits limits;
    limits.maxNestingDepth = 1;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(chain, simulation, store, grants, limits, runtime, true));
    ContextID parentContext = 0;
    TEST_OK(runtime->Submit("chain_parent", std::nullopt, parentContext));
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, parentContext)->state == ContextState::Completed);
    TEST_CHECK(runtime->Contexts().size() == 2u);
    const EventContextInfo childInfo = runtime->Contexts()[1];
    TEST_CHECK(childInfo.trigger == "child_chain");
    TEST_CHECK(childInfo.state == ContextState::Failed);
    TEST_CHECK(childInfo.diagnosticCode == "script.nesting_budget_exhausted");
    TEST_CHECK(childInfo.nestingDepth == 1u);
    TEST_CHECK(TraceContains(simulation, TraceEventKind::BudgetExhausted, "nesting_depth"));
  }

  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {Grant("parent_actor", {"event.emit"}),
                                                 Grant("child_wait", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(nested, simulation, store, grants, ExecutionLimits{}, runtime));
    ContextID parentContext = 0;
    TEST_OK(runtime->Submit("parent_actor", std::nullopt, parentContext));
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, parentContext)->state == ContextState::Failed);
    TEST_CHECK(InfoFor(*runtime, parentContext)->diagnosticCode == "event.actor_required");
  }
  return true;
}

bool TestCapabilitySandboxAndCrossSession()
{
  const Fixture capabilityFixture =
    MakeFixture({ScriptSpec{"blocked",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  local ok = pcall(function() return host.flag(flag_id) end)
  host.set_flag(flag_id, true)
  if ok then return 1 end
end
)LUAU",
                            {"state.read", "state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"readonly",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  local ok = pcall(function() host.extra = 1 end)
  if ok then host.set_flag(flag_id, true) end
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"sandbox",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  local function must_be_nil(value, name)
    if value ~= nil then error("prohibited global " .. name) end
  end
  must_be_nil(os, "os")
  must_be_nil(debug, "debug")
  must_be_nil(print, "print")
  must_be_nil(gcinfo, "gcinfo")
  must_be_nil(getfenv, "getfenv")
  must_be_nil(setfenv, "setfenv")
  must_be_nil(newproxy, "newproxy")
  must_be_nil(load, "load")
  must_be_nil(loadstring, "loadstring")
  must_be_nil(dofile, "dofile")
  must_be_nil(loadfile, "loadfile")
  must_be_nil(require, "require")
  must_be_nil(collectgarbage, "collectgarbage")
  must_be_nil(module, "module")
  must_be_nil(io, "io")
  must_be_nil(package, "package")
  if math.random ~= nil or math.randomseed ~= nil or math.noise ~= nil then
    error("prohibited math rng")
  end
  local ok1 = pcall(function() return os.execute("x") end)
  local ok2 = pcall(loadstring, "return 1")
  local ok3 = pcall(require, "x")
  if ok1 or ok2 or ok3 then error("prohibited facility reachable") end
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"self_grant",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.time()
end
)LUAU",
                            {},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"unknown_counter",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.set_counter("test.m5:campaign.counter/missing", 1)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"unknown_emit",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.emit("missing")
end
)LUAU",
                            {"event.emit"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"not_actor",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.actor()
end
)LUAU",
                            {"actor.inspect"},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"blocked_cap", "blocked_cap", "blocked", false},
                 EventSpec{"readonly_host", "readonly_host", "readonly", false},
                 EventSpec{"sandbox_probe", "sandbox_probe", "sandbox", false},
                 EventSpec{"self_grant", "self_grant", "self_grant", false},
                 EventSpec{"unknown_counter", "unknown_counter", "unknown_counter", false},
                 EventSpec{"unknown_emit", "unknown_emit", "unknown_emit", false},
                 EventSpec{"not_actor", "not_actor", "not_actor", false}});
  Simulation simulation;
  HostStore store;
  store.counters[ID(Counter)] = 1;
  store.flags[ID(Flag)] = false;
  const std::vector<CapabilityGrant> grants = {
    Grant("blocked", {"state.write"}),         Grant("readonly", {"state.write"}),
    Grant("sandbox", {"state.write"}),         Grant("self_grant", {"state.write"}),
    Grant("unknown_counter", {"state.write"}), Grant("unknown_emit", {"event.emit"}),
    Grant("not_actor", {"actor.inspect"})};
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(StartScenario(capabilityFixture, simulation, store, grants, ExecutionLimits{}, runtime, true));

  ContextID blockedContext = 0;
  TEST_OK(runtime->Submit("blocked_cap", std::nullopt, blockedContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, blockedContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, blockedContext)->diagnosticCode == "capability.denied");
  TEST_CHECK(InfoFor(*runtime, blockedContext)->diagnosticLine == 3u);
  TEST_CHECK(InfoFor(*runtime, blockedContext)->capabilities == CT::Scripting::CapabilityBit(Capability::StateWrite));
  TEST_CHECK(!store.flags[ID(Flag)]);
  TEST_CHECK(TraceContains(simulation, TraceEventKind::CapabilityDenied, "capability:state.read"));

  ContextID readonlyContext = 0;
  TEST_OK(runtime->Submit("readonly_host", std::nullopt, readonlyContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, readonlyContext)->state == ContextState::Completed);
  TEST_CHECK(!store.flags[ID(Flag)]);

  ContextID sandboxContext = 0;
  TEST_OK(runtime->Submit("sandbox_probe", std::nullopt, sandboxContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, sandboxContext)->state == ContextState::Completed);
  TEST_CHECK(store.flags[ID(Flag)]);

  ContextID selfGrantContext = 0;
  TEST_OK(runtime->Submit("self_grant", std::nullopt, selfGrantContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, selfGrantContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, selfGrantContext)->diagnosticCode == "capability.denied");
  TEST_CHECK(InfoFor(*runtime, selfGrantContext)->capabilities == 0u);

  ContextID unknownCounterContext = 0;
  ContextID unknownEmitContext = 0;
  ContextID notActorContext = 0;
  TEST_OK(runtime->Submit("unknown_counter", std::nullopt, unknownCounterContext));
  TEST_OK(runtime->Submit("unknown_emit", std::nullopt, unknownEmitContext));
  TEST_OK(runtime->Submit("not_actor", std::nullopt, notActorContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, unknownCounterContext)->diagnosticCode == "campaign.unknown_counter");
  TEST_CHECK(InfoFor(*runtime, unknownEmitContext)->diagnosticCode == "event.unknown_trigger");
  TEST_CHECK(InfoFor(*runtime, notActorContext)->diagnosticCode == "actor.not_scoped");

  const Fixture cross = MakeFixture({ScriptSpec{"mutator",
                                                "entry",
                                                "",
                                                R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                                                {"state.write"},
                                                CT::Content::ScriptHostAPIVersion}},
                                    {EventSpec{"mutate", "mutate", "mutator", false}});
  Simulation firstSimulation;
  Simulation secondSimulation;
  HostStore firstStore;
  HostStore secondStore;
  firstStore.flags[ID(Flag)] = false;
  secondStore.flags[ID(Flag)] = false;
  const std::vector<CapabilityGrant> mutateGrants = {Grant("mutator", {"state.write"})};
  std::unique_ptr<EventRuntime> firstRuntime;
  std::unique_ptr<EventRuntime> secondRuntime;
  TEST_CHECK(StartScenario(cross, firstSimulation, firstStore, mutateGrants, ExecutionLimits{}, firstRuntime));
  TEST_CHECK(StartScenario(cross, secondSimulation, secondStore, mutateGrants, ExecutionLimits{}, secondRuntime));
  TEST_CHECK(firstRuntime.get() != secondRuntime.get());
  ContextID firstContext = 0;
  TEST_OK(firstRuntime->Submit("mutate", std::nullopt, firstContext));
  TEST_OK(firstSimulation.AdvanceTick());
  TEST_CHECK(firstStore.flags[ID(Flag)]);
  TEST_CHECK(!secondStore.flags[ID(Flag)]);
  TEST_CHECK(secondSimulation.CurrentTick() == 0u);
  firstRuntime.reset();
  ContextID secondContext = 0;
  TEST_OK(secondRuntime->Submit("mutate", std::nullopt, secondContext));
  TEST_OK(secondSimulation.AdvanceTick());
  TEST_CHECK(secondStore.flags[ID(Flag)]);
  TEST_CHECK(InfoFor(*secondRuntime, secondContext)->state == ContextState::Completed);
  return true;
}

bool TestBudgetsAndDiagnostics()
{
  const Fixture stepFixture = MakeFixture({ScriptSpec{"spin",
                                                      "entry",
                                                      "",
                                                      R"LUAU(function entry()
  while true do end
end
)LUAU",
                                                      {},
                                                      CT::Content::ScriptHostAPIVersion}},
                                          {EventSpec{"spin", "spin", "spin", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxSafepointsPerResume = 300;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(stepFixture, simulation, store, {}, limits, runtime, true));
    ContextID spinContext = 0;
    TEST_OK(runtime->Submit("spin", std::nullopt, spinContext));
    TEST_OK(simulation.AdvanceTick());
    const std::optional<EventContextInfo> info = InfoFor(*runtime, spinContext);
    TEST_CHECK(info.has_value());
    TEST_CHECK(info->state == ContextState::Failed);
    TEST_CHECK(info->diagnosticCode == "script.step_budget_exhausted");
    TEST_CHECK(info->safepointsTotal > 0u);
    TEST_CHECK(TraceContains(simulation, TraceEventKind::BudgetExhausted, "safepoints"));
  }

  const Fixture yieldFixture = MakeFixture({ScriptSpec{"yielder",
                                                       "entry",
                                                       "",
                                                       R"LUAU(function entry()
  for i = 1, 100 do
    host.wait(1)
  end
end
)LUAU",
                                                       {"wait.request"},
                                                       CT::Content::ScriptHostAPIVersion}},
                                           {EventSpec{"yield", "yield", "yielder", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxSafepointsTotal = 30;
    const std::vector<CapabilityGrant> grants = {Grant("yielder", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(yieldFixture, simulation, store, grants, limits, runtime));
    ContextID yieldContext = 0;
    TEST_OK(runtime->Submit("yield", std::nullopt, yieldContext));
    bool terminal = false;
    for (int step = 0; step < 60 && !terminal; ++step)
    {
      TEST_OK(simulation.AdvanceTick());
      const std::optional<EventContextInfo> info = InfoFor(*runtime, yieldContext);
      TEST_CHECK(info.has_value());
      terminal = info->state == ContextState::Failed || info->state == ContextState::Completed;
    }
    TEST_CHECK(terminal);
    const std::optional<EventContextInfo> info = InfoFor(*runtime, yieldContext);
    TEST_CHECK(info->state == ContextState::Failed);
    TEST_CHECK(info->diagnosticCode == "script.step_budget_exhausted");
    TEST_CHECK(info->resumes < 100u);
  }

  const Fixture hostCallFixture = MakeFixture({ScriptSpec{"caller",
                                                          "entry",
                                                          "",
                                                          R"LUAU(function entry()
  for i = 1, 50 do
    host.time()
  end
end
)LUAU",
                                                          {"time.read"},
                                                          CT::Content::ScriptHostAPIVersion}},
                                              {EventSpec{"call", "call", "caller", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxHostCalls = 4;
    const std::vector<CapabilityGrant> grants = {Grant("caller", {"time.read"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(hostCallFixture, simulation, store, grants, limits, runtime, true));
    ContextID callContext = 0;
    TEST_OK(runtime->Submit("call", std::nullopt, callContext));
    TEST_OK(simulation.AdvanceTick());
    const std::optional<EventContextInfo> info = InfoFor(*runtime, callContext);
    TEST_CHECK(info->state == ContextState::Failed);
    TEST_CHECK(info->diagnosticCode == "script.host_call_budget_exhausted");
    TEST_CHECK(info->hostCalls == 4u);
    TEST_CHECK(TraceContains(simulation, TraceEventKind::BudgetExhausted, "host_calls"));
  }

  const Fixture marker = MakeFixture(
    {ScriptSpec{"marker",
                "entry",
                "",
                R"LUAU(function entry()
end
)LUAU",
                {},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"long_error",
                "entry",
                "",
                R"LUAU(function entry()
  local text = string.rep("x", 500)
  error(text)
end
)LUAU",
                {},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"parent_emit",
                "entry",
                "",
                R"LUAU(function entry()
  host.emit("mark")
end
)LUAU",
                {"event.emit"},
                CT::Content::ScriptHostAPIVersion}},
    {EventSpec{"mark", "mark", "marker", false}, EventSpec{"long_error", "long_error", "long_error", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxContexts = 2;
    limits.maxDiagnosticLength = 32;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(marker, simulation, store, {}, limits, runtime));
    ContextID first = 0;
    ContextID second = 0;
    ContextID refused = 0;
    TEST_OK(runtime->Submit("mark", std::nullopt, first));
    TEST_OK(runtime->Submit("mark", std::nullopt, second));
    TEST_ERROR(runtime->Submit("mark", std::nullopt, refused), ErrorCategory::ResourceExhausted,
               "script.context_limit_exceeded");
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(runtime->Contexts().size() == 2u);
    ContextID third = 0;
    TEST_OK(runtime->Submit("mark", std::nullopt, third));
    TEST_CHECK(runtime->Contexts().size() == 2u);
    TEST_CHECK(runtime->Contexts()[0].id == second);
    TEST_CHECK(runtime->Contexts()[1].id == third);
    TEST_CHECK(!runtime->Context(1).has_value());

    ContextID errorContext = 0;
    TEST_OK(runtime->Submit("long_error", std::nullopt, errorContext));
    TEST_OK(simulation.AdvanceTick());
    const std::optional<EventContextInfo> errorInfo = InfoFor(*runtime, errorContext);
    TEST_CHECK(errorInfo->state == ContextState::Failed);
    TEST_CHECK(errorInfo->diagnosticCode == "script.runtime_error");
    TEST_CHECK(errorInfo->diagnosticMessage.size() <= limits.maxDiagnosticLength);
    TEST_CHECK(errorInfo->diagnosticLine == 3u);
  }

  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxMemoryBytes = 2u * 1024u * 1024u;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(stepFixture, simulation, store, {}, limits, runtime));
    TEST_CHECK(runtime->VMMemoryBytes() < limits.maxMemoryBytes);
  }
  const Fixture memoryFixture =
    MakeFixture({ScriptSpec{"allocate",
                            "entry",
                            "",
                            R"LUAU(function entry()
  local values = {}
  for i = 1, 200000 do
    values[i] = string.rep("x", 128)
  end
end
)LUAU",
                            {},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"mark",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"allocate", "allocate", "allocate", false}, EventSpec{"mark", "mark", "mark", false}});
  {
    Simulation simulation;
    HostStore store;
    store.flags[ID(Flag)] = false;
    ExecutionLimits limits;
    limits.maxMemoryBytes = 2u * 1024u * 1024u;
    const std::vector<CapabilityGrant> grants = {Grant("mark", {"state.write"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(memoryFixture, simulation, store, grants, limits, runtime, true));
    ContextID hogContext = 0;
    ContextID markContext = 0;
    TEST_OK(runtime->Submit("allocate", std::nullopt, hogContext));
    TEST_OK(runtime->Submit("mark", std::nullopt, markContext));
    TEST_OK(simulation.AdvanceTick());
    const std::optional<EventContextInfo> hogInfo = InfoFor(*runtime, hogContext);
    TEST_CHECK(hogInfo->state == ContextState::Failed);
    TEST_CHECK(hogInfo->diagnosticCode == "script.memory_budget_exhausted");
    TEST_CHECK(InfoFor(*runtime, markContext)->state == ContextState::Completed);
    TEST_CHECK(store.flags[ID(Flag)]);
    TEST_CHECK(runtime->VMPeakMemoryBytes() <= limits.maxMemoryBytes);
  }
  return true;
}

bool TestFailureIsolationCancellationAndInvalidation()
{
  const Fixture fixture = MakeFixture(
    {ScriptSpec{"crash",
                "entry",
                "",
                R"LUAU(function entry()
  error("controlled crash")
end
)LUAU",
                {},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"okflag",
                "entry",
                "",
                R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                {"state.write"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"waitlong",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(10)
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"yieldbad",
                "entry",
                "",
                R"LUAU(function entry()
  coroutine.yield()
end
)LUAU",
                {"wait.request"},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"childcrash",
                "entry",
                "",
                R"LUAU(function entry()
  error("child crash")
end
)LUAU",
                {},
                CT::Content::ScriptHostAPIVersion},
     ScriptSpec{"parent",
                "entry",
                "",
                R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.emit("child_crash")
  host.set_flag(flag_id, true)
end
)LUAU",
                {"event.emit", "state.write"},
                CT::Content::ScriptHostAPIVersion}},
    {EventSpec{"crash", "crash", "crash", false}, EventSpec{"okflag", "okflag", "okflag", false},
     EventSpec{"wait_ev", "wait_ev", "waitlong", false}, EventSpec{"wait_actor", "wait_actor", "waitlong", true},
     EventSpec{"yieldbad", "yieldbad", "yieldbad", false}, EventSpec{"parent", "parent", "parent", false},
     EventSpec{"child_crash", "child_crash", "childcrash", false}});
  Simulation simulation;
  HostStore store;
  store.flags[ID(Flag)] = false;
  const std::vector<CapabilityGrant> grants = {Grant("okflag", {"state.write"}), Grant("waitlong", {"wait.request"}),
                                               Grant("yieldbad", {"wait.request"}),
                                               Grant("parent", {"event.emit", "state.write"})};
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(StartScenario(fixture, simulation, store, grants, ExecutionLimits{}, runtime, true));

  ContextID crashContext = 0;
  ContextID okContext = 0;
  TEST_OK(runtime->Submit("crash", std::nullopt, crashContext));
  TEST_OK(runtime->Submit("okflag", std::nullopt, okContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, crashContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, crashContext)->diagnosticCode == "script.runtime_error");
  TEST_CHECK(InfoFor(*runtime, crashContext)->diagnosticLine == 2u);
  TEST_CHECK(InfoFor(*runtime, okContext)->state == ContextState::Completed);
  TEST_CHECK(store.flags[ID(Flag)]);
  TEST_CHECK(TraceContains(simulation, TraceEventKind::EventFailed, "crash:script.runtime_error"));
  TEST_CHECK(TraceContains(simulation, TraceEventKind::EventCompleted, "okflag"));

  store.flags[ID(Flag)] = false;
  ContextID parentContext = 0;
  TEST_OK(runtime->Submit("parent", std::nullopt, parentContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, parentContext)->state == ContextState::Completed);
  TEST_CHECK(store.flags[ID(Flag)]);
  TEST_CHECK(runtime->Contexts().size() == 4u);
  const EventContextInfo childInfo = runtime->Contexts()[3];
  TEST_CHECK(childInfo.trigger == "child_crash");
  TEST_CHECK(childInfo.state == ContextState::Failed);
  TEST_CHECK(childInfo.diagnosticCode == "script.runtime_error");
  TEST_CHECK(childInfo.nestingDepth == 1u);

  ContextID yieldContext = 0;
  TEST_OK(runtime->Submit("yieldbad", std::nullopt, yieldContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, yieldContext)->state == ContextState::Failed);
  TEST_CHECK(InfoFor(*runtime, yieldContext)->diagnosticCode == "script.invalid_yield");

  ContextID waitContext = 0;
  TEST_OK(runtime->Submit("wait_ev", std::nullopt, waitContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, waitContext)->state == ContextState::Waiting);
  TEST_OK(runtime->Cancel(waitContext));
  TEST_CHECK(InfoFor(*runtime, waitContext)->state == ContextState::Cancelled);
  TEST_CHECK(InfoFor(*runtime, waitContext)->diagnosticCode == "event.cancelled");
  TEST_ERROR(runtime->Cancel(waitContext), ErrorCategory::Refused, "event.context_terminal");
  TEST_ERROR(runtime->Cancel(9999), ErrorCategory::Validation, "event.invalid_context");
  for (int step = 0; step < 12; ++step)
    TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, waitContext)->state == ContextState::Cancelled);
  TEST_CHECK(InfoFor(*runtime, waitContext)->resumes == 1u);
  TEST_CHECK(TraceContains(simulation, TraceEventKind::EventCancelled, "wait_ev:event.cancelled"));

  EntityID actor;
  TEST_OK(simulation.CreateEntity(actor));
  TEST_OK(simulation.SetEntityPayload(actor, EntityPayload{3, 30}));
  ContextID actorContext = 0;
  TEST_OK(runtime->Submit("wait_actor", actor, actorContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, actorContext)->state == ContextState::Waiting);
  TEST_OK(simulation.DestroyEntity(actor));
  TEST_CHECK(runtime->InvalidateActor(actor) == 1u);
  TEST_CHECK(InfoFor(*runtime, actorContext)->state == ContextState::Invalidated);
  TEST_CHECK(InfoFor(*runtime, actorContext)->diagnosticCode == "actor.invalidated");
  TEST_ERROR(runtime->Submit("wait_actor", actor, actorContext), ErrorCategory::Validation, "event.invalid_actor");
  TEST_CHECK(TraceContains(simulation, TraceEventKind::ContextInvalidated, "wait_actor:actor.invalidated"));

  EntityID secondActor;
  TEST_OK(simulation.CreateEntity(secondActor));
  TEST_OK(simulation.SetEntityPayload(secondActor, EntityPayload{4, 40}));
  ContextID autoContext = 0;
  TEST_OK(runtime->Submit("wait_actor", secondActor, autoContext));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, autoContext)->state == ContextState::Waiting);
  TEST_OK(simulation.DestroyEntity(secondActor));
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, autoContext)->state == ContextState::Invalidated);
  TEST_CHECK(InfoFor(*runtime, autoContext)->diagnosticCode == "actor.invalidated");

  ContextID liveContext = 0;
  TEST_OK(runtime->Submit("okflag", std::nullopt, liveContext));
  TEST_CHECK(runtime->InvalidateAll("session.terminated", "Session terminated") >= 1u);
  TEST_CHECK(InfoFor(*runtime, liveContext)->state == ContextState::Invalidated);
  TEST_CHECK(InfoFor(*runtime, liveContext)->diagnosticCode == "session.terminated");
  TEST_OK(simulation.AdvanceTick());
  TEST_CHECK(InfoFor(*runtime, liveContext)->state == ContextState::Invalidated);
  return true;
}

bool TestRuntimeCleanupExceptionsAndSharedHeap()
{
  const Fixture cleanupFixture = MakeFixture({ScriptSpec{"simple",
                                                         "entry",
                                                         "",
                                                         R"LUAU(function entry()
end
)LUAU",
                                                         {},
                                                         CT::Content::ScriptHostAPIVersion}},
                                             {EventSpec{"simple", "simple", "simple", false}});
  {
    Simulation simulation;
    HostStore store;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(cleanupFixture, simulation, store, {}, ExecutionLimits{}, runtime));
    ContextID context = 0;
    TEST_OK(runtime->Submit("simple", std::nullopt, context));
    runtime.reset();
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(simulation.CurrentTick() == 1u);
  }

  const Fixture exceptionFixture =
    MakeFixture({ScriptSpec{"thrower",
                            "entry",
                            "",
                            R"LUAU(function entry()
  host.counter("test.m5:campaign.counter/supplies")
end
)LUAU",
                            {"state.read"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"mark",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"throw_ev", "throw_ev", "thrower", false}, EventSpec{"mark", "mark", "mark", false}});
  {
    Simulation simulation;
    HostStore store;
    store.counters[ID(Counter)] = 7;
    store.flags[ID(Flag)] = false;
    store.throwOnReadCounter = true;
    const std::vector<CapabilityGrant> grants = {Grant("thrower", {"state.read"}), Grant("mark", {"state.write"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(exceptionFixture, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextID throwContext = 0;
    ContextID markContext = 0;
    TEST_OK(runtime->Submit("throw_ev", std::nullopt, throwContext));
    TEST_OK(runtime->Submit("mark", std::nullopt, markContext));
    TEST_OK(simulation.AdvanceTick());
    const std::optional<EventContextInfo> throwInfo = InfoFor(*runtime, throwContext);
    TEST_CHECK(throwInfo->state == ContextState::Failed);
    TEST_CHECK(throwInfo->diagnosticCode == "script.runtime_error");
    TEST_CHECK(throwInfo->hostCalls == 1u);
    TEST_CHECK(InfoFor(*runtime, markContext)->state == ContextState::Completed);
    TEST_CHECK(store.flags[ID(Flag)]);
    TEST_CHECK(runtime->VMMemoryBytes() <= runtime->Limits().maxMemoryBytes);
  }

  const Fixture memoryFixture =
    MakeFixture({ScriptSpec{"retain",
                            "entry",
                            "",
                            R"LUAU(function entry()
  local retained = string.rep("x", 1024 * 1024)
  host.wait(1)
  if #retained ~= 1024 * 1024 then
    error("retained value changed")
  end
end
)LUAU",
                            {"wait.request"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"large",
                            "entry",
                            "",
                            R"LUAU(function entry()
  local temp = string.rep("y", 3584 * 1024)
  if #temp ~= 3584 * 1024 then
    error("short allocation")
  end
end
)LUAU",
                            {},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"retain", "retain", "retain", false}, EventSpec{"large", "large", "large", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.maxMemoryBytes = 4u * 1024u * 1024u;
    const std::vector<CapabilityGrant> grants = {Grant("retain", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(StartScenario(memoryFixture, simulation, store, grants, limits, runtime, true));
    ContextID retainContext = 0;
    ContextID largeContext = 0;
    TEST_OK(runtime->Submit("retain", std::nullopt, retainContext));
    TEST_OK(runtime->Submit("large", std::nullopt, largeContext));
    TEST_OK(simulation.AdvanceTick());
    TEST_CHECK(InfoFor(*runtime, retainContext)->state == ContextState::Waiting);
    const std::optional<EventContextInfo> largeInfo = InfoFor(*runtime, largeContext);
    TEST_CHECK(largeInfo->state == ContextState::Failed);
    TEST_CHECK(largeInfo->diagnosticCode == "script.memory_budget_exhausted");
    TEST_CHECK(TraceContains(simulation, TraceEventKind::BudgetExhausted, "memory"));
    TEST_CHECK(runtime->VMPeakMemoryBytes() <= limits.maxMemoryBytes);
    TEST_OK(runtime->Cancel(retainContext));
    TEST_CHECK(InfoFor(*runtime, retainContext)->state == ContextState::Cancelled);
  }
  return true;
}

bool TestDeterminismTracingAndCapabilityTokens()
{
  TEST_CHECK(std::string_view(CT::Scripting::ToString(Capability::TimeRead)) == "time.read");
  TEST_CHECK(std::string_view(CT::Scripting::ToString(Capability::EventEmit)) == "event.emit");
  TEST_CHECK(CT::Scripting::CapabilityFromToken("state.write").has_value());
  TEST_CHECK(CT::Scripting::CapabilityFromToken("rng.draw") == Capability::RNGDraw);
  TEST_CHECK(!CT::Scripting::CapabilityFromToken("magic.read").has_value());
  TEST_CHECK(CT::Scripting::CapabilityBit(Capability::StateRead) == 2u);
  TEST_CHECK(CT::Scripting::AllCapabilityBits() == 2047u);

  const Fixture fixture =
    MakeFixture({ScriptSpec{"draw",
                            "entry",
                            "",
                            R"LUAU(local counter_id = "test.m5:campaign.counter/supplies"
local flag_id = "test.m5:campaign.flag/marker"
function entry()
  local roll = host.random(1000000000)
  host.set_counter(counter_id, roll)
  host.wait(1)
  host.set_flag(flag_id, roll > 0)
end
)LUAU",
                            {"rng.draw", "state.write", "wait.request"},
                            CT::Content::ScriptHostAPIVersion},
                 ScriptSpec{"simple",
                            "entry",
                            "",
                            R"LUAU(local flag_id = "test.m5:campaign.flag/second"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                            {"state.write"},
                            CT::Content::ScriptHostAPIVersion}},
                {EventSpec{"draw", "draw", "draw", false}, EventSpec{"simple", "simple", "simple", false}});
  const std::vector<CapabilityGrant> grants = {Grant("draw", {"rng.draw", "state.write", "wait.request"}),
                                               Grant("simple", {"state.write"})};

  auto run = [&](std::uint64_t seed, bool traceEnabled, bool reverseSources, std::string& semanticText,
                 std::string& traceText, std::int64_t& counterValue, bool& flagValue,
                 std::uint64_t& simulationFingerprint) -> bool
  {
    Simulation simulation;
    HostStore store;
    store.counters[ID(Counter)] = 0;
    store.flags[ID(Flag)] = false;
    store.flags[ID(SecondFlag)] = false;
    store.simulation = &simulation;
    if (traceEnabled)
      if (!ReportFailure("configure_trace", simulation.ConfigureTrace(CT::Sim::TraceOptions{true, 4096})))
        return false;
    if (!ReportFailure("add_rng_stream", simulation.AddRNGStream("campaign", seed)))
      return false;
    std::vector<ScriptSource> sources = fixture.sources;
    if (reverseSources)
      std::reverse(sources.begin(), sources.end());
    HostCallbacks callbacks = CallbacksFor(store);
    std::unique_ptr<EventRuntime> runtime;
    if (!ReportFailure("EventRuntime::create", EventRuntime::Create(*fixture.content, simulation, sources, grants,
                                                                    ExecutionLimits{}, callbacks, runtime)))
      return false;
    if (!ReportFailure("initialize", simulation.Initialize(fixture.content, 0)))
      return false;
    ContextID drawContext = 0;
    ContextID simpleContext = 0;
    if (!ReportFailure("submit draw", runtime->Submit("draw", std::nullopt, drawContext)))
      return false;
    if (!ReportFailure("submit simple", runtime->Submit("simple", std::nullopt, simpleContext)))
      return false;
    if (!ReportFailure("advance 1", simulation.AdvanceTick()))
      return false;
    if (!ReportFailure("advance 2", simulation.AdvanceTick()))
      return false;
    const std::optional<EventContextInfo> info = runtime->Context(drawContext);
    if (!info.has_value() || info->state != ContextState::Completed)
      return false;
    semanticText.clear();
    runtime->AppendSemanticText(semanticText);
    traceText = simulation.TraceText();
    counterValue = store.counters[ID(Counter)];
    flagValue = store.flags[ID(Flag)];
    simulationFingerprint = simulation.StateFingerprint();
    return true;
  };

  std::string firstText;
  std::string firstTrace;
  std::int64_t firstCounter = 0;
  bool firstFlag = false;
  std::uint64_t firstFingerprint = 0;
  std::string secondText;
  std::string secondTrace;
  std::int64_t secondCounter = 0;
  bool secondFlag = false;
  std::uint64_t secondFingerprint = 0;
  TEST_CHECK(run(12345, false, false, firstText, firstTrace, firstCounter, firstFlag, firstFingerprint));
  TEST_CHECK(run(12345, true, true, secondText, secondTrace, secondCounter, secondFlag, secondFingerprint));
  TEST_CHECK(firstText == secondText);
  TEST_CHECK(firstCounter == secondCounter);
  TEST_CHECK(secondCounter > 0);
  TEST_CHECK(firstFlag == secondFlag);
  TEST_CHECK(firstFingerprint == secondFingerprint);
  TEST_CHECK(firstTrace.empty());
  TEST_CHECK(secondTrace.find("host_operation") != std::string::npos);
  TEST_CHECK(secondTrace.find("random:1000000000") != std::string::npos);
  TEST_CHECK(secondTrace.find("context_waiting") != std::string::npos);

  std::string thirdText;
  std::string thirdTrace;
  std::int64_t thirdCounter = 0;
  bool thirdFlag = false;
  std::uint64_t thirdFingerprint = 0;
  TEST_CHECK(run(54321, false, false, thirdText, thirdTrace, thirdCounter, thirdFlag, thirdFingerprint));
  TEST_CHECK(thirdCounter != secondCounter);
  TEST_CHECK(thirdText != secondText);
  return true;
}

} // namespace

int main()
{
  if (!TestCreationValidationAndCompileErrors())
    return 1;
  if (!TestExecutionWaitCapabilitiesAndActor())
    return 1;
  if (!TestSchedulingFairnessAndNesting())
    return 1;
  if (!TestCapabilitySandboxAndCrossSession())
    return 1;
  if (!TestBudgetsAndDiagnostics())
    return 1;
  if (!TestFailureIsolationCancellationAndInvalidation())
    return 1;
  if (!TestRuntimeCleanupExceptionsAndSharedHeap())
    return 1;
  if (!TestDeterminismTracingAndCapabilityTokens())
    return 1;
  std::cout << "m5-runtime: all checks passed\n";
  return 0;
}
