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

using ct::content::ContentFamily;
using ct::content::ContentId;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::ContentReference;
using ct::content::EventContextKind;
using ct::content::EventDefinition;
using ct::content::PackageCatalog;
using ct::content::ResolvedContent;
using ct::content::ScriptDefinition;
using ct::content::ScriptSource;
using ct::core::ErrorCategory;
using ct::core::Status;
using ct::scripting::Capability;
using ct::scripting::CapabilityGrant;
using ct::scripting::ContextId;
using ct::scripting::ContextState;
using ct::scripting::EventContextInfo;
using ct::scripting::EventRuntime;
using ct::scripting::ExecutionLimits;
using ct::scripting::HostCallbacks;
using ct::sim::EntityId;
using ct::sim::EntityPayload;
using ct::sim::Simulation;
using ct::sim::TraceEvent;
using ct::sim::TraceEventKind;

constexpr std::string_view kCounter = "test.m5:campaign.counter/supplies";
constexpr std::string_view kFlag = "test.m5:campaign.flag/marker";
constexpr std::string_view kSecondFlag = "test.m5:campaign.flag/second";

ContentId id(std::string_view text)
{
  ContentId value;
  const Status status = ContentId::parse(text, value);
  if (!status)
    std::abort();
  return value;
}

struct ScriptSpec final
{
  std::string name{};
  std::string entry{"entry"};
  std::string source_path{};
  std::string source{};
  std::vector<std::string> capabilities{};
  std::uint32_t host_api{ct::content::kScriptHostApiVersion};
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

Fixture make_fixture(const std::vector<ScriptSpec>& scripts, const std::vector<EventSpec>& events)
{
  Fixture fixture;
  ContentPackage package;
  Status status = ct::content::parse_package_id("m5_runtime_fixture", package.id);
  if (!status)
    std::abort();
  status = ct::content::PackageVersion::parse("1.0.0", package.version);
  if (!status)
    std::abort();
  status = ct::content::parse_contributor_id("m5_runtime_author", package.contributor);
  if (!status)
    std::abort();
  ct::content::ContentNamespace name_space;
  status = ct::content::parse_content_namespace("test.m5", name_space);
  if (!status)
    std::abort();
  package.owned_namespaces.push_back(name_space);
  ContentFamily script_family;
  status = ct::content::parse_content_family(ct::content::kScriptDefinitionFamily, script_family);
  if (!status)
    std::abort();

  for (const ScriptSpec& spec : scripts)
  {
    ScriptDefinition definition;
    definition.id = id("test.m5:script.definition/" + spec.name);
    definition.label = "Script " + spec.name;
    definition.description = "";
    definition.source = spec.source_path.empty() ? "scripts/" + spec.name + ".luau" : spec.source_path;
    definition.entry = spec.entry;
    definition.host_api_version = spec.host_api;
    definition.requested_capabilities = spec.capabilities;
    package.definitions.emplace_back(definition);
    ScriptSource source;
    source.path = definition.source;
    source.text = spec.source;
    fixture.sources.push_back(std::move(source));
  }

  for (const EventSpec& spec : events)
  {
    EventDefinition definition;
    definition.id = id("test.m5:event.definition/" + spec.name);
    definition.label = "Event " + spec.name;
    definition.description = "";
    definition.trigger = spec.trigger;
    definition.context = spec.actor ? EventContextKind::actor : EventContextKind::campaign;
    definition.script = ContentReference{script_family, id("test.m5:script.definition/" + spec.script)};
    package.definitions.emplace_back(definition);
  }

  PackageCatalog catalog;
  status = catalog.add(package);
  if (!status)
  {
    std::cerr << "fixture package error: " << status.diagnostics().front().code << ": "
              << status.diagnostics().front().message << '\n';
    std::abort();
  }
  ContentProfile profile;
  profile.name = "m5_runtime_profile";
  profile.packages.push_back(package.id);
  status = ct::content::resolve_content(catalog, profile, fixture.content);
  if (!status)
  {
    std::cerr << "fixture resolve error: " << status.diagnostics().front().code << ": "
              << status.diagnostics().front().message << '\n';
    std::abort();
  }
  return fixture;
}

struct HostStore final
{
  std::map<ContentId, std::int64_t> counters{};
  std::map<ContentId, bool> flags{};
  Simulation* simulation{nullptr};
  bool throw_on_read_counter{false};
};

Status store_read_counter(void* context, const ContentId& counter_id, std::int64_t& out)
{
  HostStore* store = static_cast<HostStore*>(context);
  if (store->throw_on_read_counter)
    throw std::runtime_error("host callback failure");
  const auto iterator = store->counters.find(counter_id);
  if (iterator == store->counters.end())
    return Status::error(ErrorCategory::validation, "campaign.unknown_counter", "Counter is unknown");
  out = iterator->second;
  return Status::ok();
}

Status store_read_flag(void* context, const ContentId& flag_id, bool& out)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->flags.find(flag_id);
  if (iterator == store->flags.end())
    return Status::error(ErrorCategory::validation, "campaign.unknown_flag", "Flag is unknown");
  out = iterator->second;
  return Status::ok();
}

Status store_write_counter(void* context, const ContentId& counter_id, std::int64_t value)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->counters.find(counter_id);
  if (iterator == store->counters.end())
    return Status::error(ErrorCategory::validation, "campaign.unknown_counter", "Counter is unknown");
  if (value < -1000000000 || value > 1000000000)
    return Status::error(ErrorCategory::validation, "campaign.counter_out_of_range", "Counter value is out of range");
  iterator->second = value;
  return Status::ok();
}

Status store_write_flag(void* context, const ContentId& flag_id, bool value)
{
  HostStore* store = static_cast<HostStore*>(context);
  const auto iterator = store->flags.find(flag_id);
  if (iterator == store->flags.end())
    return Status::error(ErrorCategory::validation, "campaign.unknown_flag", "Flag is unknown");
  iterator->second = value;
  return Status::ok();
}

Status store_actor_info(void* context, EntityId actor, EntityPayload& payload, bool& has_payload)
{
  HostStore* store = static_cast<HostStore*>(context);
  if (store->simulation == nullptr || !store->simulation->entities().is_alive(actor))
    return Status::error(ErrorCategory::validation, "actor.invalidated", "Actor handle is not live");
  has_payload = false;
  if (!store->simulation->entities().has_payload(actor))
    return Status::ok();
  const Status status = store->simulation->entities().get_payload(actor, payload);
  if (!status)
    return status;
  has_payload = true;
  return Status::ok();
}

HostCallbacks callbacks_for(HostStore& store)
{
  HostCallbacks callbacks;
  callbacks.context = &store;
  callbacks.read_counter = &store_read_counter;
  callbacks.read_flag = &store_read_flag;
  callbacks.write_counter = &store_write_counter;
  callbacks.write_flag = &store_write_flag;
  callbacks.actor_info = &store_actor_info;
  return callbacks;
}

CapabilityGrant grant(std::string_view script_name, std::initializer_list<const char*> capabilities)
{
  CapabilityGrant result;
  result.script = id("test.m5:script.definition/" + std::string(script_name));
  for (const char* capability : capabilities)
    result.capabilities.emplace_back(capability);
  return result;
}

bool report_failure(const char* stage, const Status& status)
{
  if (status)
    return true;
  std::cerr << "FAIL " << stage << ": " << status.diagnostics().front().code << ": "
            << status.diagnostics().front().message << '\n';
  return false;
}

bool start_scenario(const Fixture& fixture, Simulation& simulation, HostStore& store,
                    const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                    std::unique_ptr<EventRuntime>& runtime, bool trace_enabled = false)
{
  store.simulation = &simulation;
  if (trace_enabled)
  {
    if (!report_failure("configure_trace", simulation.configure_trace(ct::sim::TraceOptions{true, 4096})))
      return false;
  }
  if (!report_failure("add_rng_stream", simulation.add_rng_stream("campaign", 12345)))
    return false;
  HostCallbacks callbacks = callbacks_for(store);
  if (!report_failure("EventRuntime::create", EventRuntime::create(*fixture.content, simulation, fixture.sources,
                                                                   grants, limits, callbacks, runtime)))
    return false;
  if (runtime == nullptr)
    return false;
  if (!report_failure("initialize", simulation.initialize(fixture.content, 0)))
    return false;
  return true;
}

std::optional<EventContextInfo> info_for(const EventRuntime& runtime, ContextId context_id)
{
  return runtime.context(context_id);
}

bool trace_contains(const Simulation& simulation, TraceEventKind kind, std::string_view label)
{
  for (const TraceEvent& event : simulation.trace())
    if (event.kind == kind && event.label == label)
      return true;
  return false;
}

bool test_creation_validation_and_compile_errors()
{
  const Fixture valid = make_fixture({ScriptSpec{"ok",
                                                 "entry",
                                                 "",
                                                 R"LUAU(function entry()
end
)LUAU",
                                                 {},
                                                 ct::content::kScriptHostApiVersion}},
                                     {EventSpec{"go", "go", "ok", false}});
  Simulation simulation;
  HostStore store;
  std::unique_ptr<EventRuntime> runtime;
  HostCallbacks callbacks = callbacks_for(store);
  TEST_OK(EventRuntime::create(*valid.content, simulation, valid.sources, {}, ExecutionLimits{}, callbacks, runtime));
  TEST_CHECK(runtime != nullptr);
  TEST_CHECK(runtime->compiled_script_count() == 1u);
  TEST_CHECK(runtime->vm_memory_bytes() > 0u);
  TEST_CHECK(runtime->vm_peak_memory_bytes() >= runtime->vm_memory_bytes());
  TEST_CHECK(simulation.registered_system_count() == 1u);
  TEST_CHECK(runtime->contexts().empty());
  EventRuntime* const original = runtime.get();
  {
    EventRuntime* unchanged = runtime.get();
    std::vector<ScriptSource> missing;
    TEST_ERROR(EventRuntime::create(*valid.content, simulation, missing, {}, ExecutionLimits{}, callbacks, runtime),
               ErrorCategory::validation, "script.missing_source");
    TEST_CHECK(runtime.get() == unchanged);
    (void)original;
  }

  const Fixture syntax_error = make_fixture({ScriptSpec{"broken",
                                                        "entry",
                                                        "",
                                                        R"LUAU(function entry( end
)LUAU",
                                                        {},
                                                        ct::content::kScriptHostApiVersion}},
                                            {EventSpec{"go", "go", "broken", false}});
  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.max_diagnostic_length = 24;
    const Status failed =
      EventRuntime::create(*syntax_error.content, fresh, syntax_error.sources, {}, limits, callbacks, runtime);
    TEST_ERROR(failed, ErrorCategory::validation, "script.compile_failed");
    TEST_CHECK(failed.diagnostics().front().message.size() <= limits.max_diagnostic_length);
  }

  const Fixture missing_entry = make_fixture({ScriptSpec{"badentry",
                                                         "entry",
                                                         "",
                                                         R"LUAU(function other()
end
)LUAU",
                                                         {},
                                                         ct::content::kScriptHostApiVersion}},
                                             {EventSpec{"go", "go", "badentry", false}});
  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.max_diagnostic_length = 24;
    const Status status =
      EventRuntime::create(*missing_entry.content, fresh, missing_entry.sources, {}, limits, callbacks, runtime);
    TEST_ERROR(status, ErrorCategory::validation, "script.invalid_entry");
  }

  const Fixture top_error = make_fixture({ScriptSpec{"top",
                                                     "entry",
                                                     "",
                                                     R"LUAU(error("boot failure")
function entry()
end
)LUAU",
                                                     {},
                                                     ct::content::kScriptHostApiVersion}},
                                         {EventSpec{"go", "go", "top", false}});
  {
    Simulation fresh;
    TEST_ERROR(
      EventRuntime::create(*top_error.content, fresh, top_error.sources, {}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::validation, "script.load_failed");
  }

  const Fixture top_host = make_fixture({ScriptSpec{"tophost",
                                                    "entry",
                                                    "",
                                                    R"LUAU(local _ = host.time()
function entry()
end
)LUAU",
                                                    {"time.read"},
                                                    ct::content::kScriptHostApiVersion}},
                                        {EventSpec{"go", "go", "tophost", false}});
  {
    Simulation fresh;
    const std::vector<CapabilityGrant> grants = {grant("tophost", {"time.read"})};
    TEST_ERROR(
      EventRuntime::create(*top_host.content, fresh, top_host.sources, grants, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::validation, "script.host_unavailable");
  }

  const Fixture unknown_capability = make_fixture({ScriptSpec{"unknowncap",
                                                              "entry",
                                                              "",
                                                              R"LUAU(function entry()
end
)LUAU",
                                                              {"magic.read"},
                                                              ct::content::kScriptHostApiVersion}},
                                                  {EventSpec{"go", "go", "unknowncap", false}});
  {
    Simulation fresh;
    TEST_ERROR(EventRuntime::create(*unknown_capability.content, fresh, unknown_capability.sources, {},
                                    ExecutionLimits{}, callbacks, runtime),
               ErrorCategory::validation, "script.unknown_capability");
    CapabilityGrant bad_grant;
    bad_grant.script = id("test.m5:campaign.counter/supplies");
    bad_grant.capabilities = {"state.read"};
    TEST_ERROR(
      EventRuntime::create(*valid.content, fresh, valid.sources, {bad_grant}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::validation, "script.invalid_grant");
    CapabilityGrant bad_token = grant("ok", {"magic.read"});
    TEST_ERROR(
      EventRuntime::create(*valid.content, fresh, valid.sources, {bad_token}, ExecutionLimits{}, callbacks, runtime),
      ErrorCategory::validation, "script.invalid_grant");
  }

  {
    Simulation fresh;
    HostCallbacks empty;
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, valid.sources, {}, ExecutionLimits{}, empty, runtime),
               ErrorCategory::validation, "script.invalid_content");
  }

  {
    Simulation fresh;
    ExecutionLimits limits;
    limits.max_source_bytes = 5;
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::resource_exhausted, "script.source_limit_exceeded");
    limits = ExecutionLimits{};
    limits.max_source_files = 0;
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::resource_exhausted, "script.source_limit_exceeded");
    limits = ExecutionLimits{};
    limits.max_compiled_bytes = 1;
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::resource_exhausted, "script.compiled_limit_exceeded");
    limits = ExecutionLimits{};
    limits.max_memory_bytes = 256;
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, valid.sources, {}, limits, callbacks, runtime),
               ErrorCategory::resource_exhausted, "script.memory_budget_exhausted");
  }

  {
    Simulation fresh;
    std::vector<ScriptSource> duplicate = valid.sources;
    duplicate.push_back(valid.sources.front());
    TEST_ERROR(EventRuntime::create(*valid.content, fresh, duplicate, {}, ExecutionLimits{}, callbacks, runtime),
               ErrorCategory::validation, "script.invalid_content");
  }
  return true;
}

bool test_execution_wait_capabilities_and_actor()
{
  const Fixture fixture = make_fixture(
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
                ct::content::kScriptHostApiVersion},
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
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"neg",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(-1)
end
)LUAU",
                {"wait.request"},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"frac",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(1.5)
end
)LUAU",
                {"wait.request"},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"huge",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(4)
end
)LUAU",
                {"wait.request"},
                ct::content::kScriptHostApiVersion},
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
                ct::content::kScriptHostApiVersion}},
    {EventSpec{"go_actor", "go_actor", "waiter", true}, EventSpec{"go_campaign", "go_campaign", "waiter", false},
     EventSpec{"zero_wait", "zero_wait", "zero", false}, EventSpec{"neg_wait", "neg_wait", "neg", false},
     EventSpec{"frac_wait", "frac_wait", "frac", false}, EventSpec{"huge_wait", "huge_wait", "huge", false},
     EventSpec{"inner_wait", "inner_wait", "inner", false}});
  Simulation simulation;
  HostStore store;
  store.counters[id(kCounter)] = 7;
  store.flags[id(kFlag)] = false;
  const std::vector<CapabilityGrant> grants = {
    grant("waiter", {"state.read", "state.write", "actor.inspect", "rng.draw", "wait.request", "time.read"}),
    grant("zero", {"state.write", "wait.request"}),
    grant("neg", {"wait.request"}),
    grant("frac", {"wait.request"}),
    grant("huge", {"wait.request"}),
    grant("inner", {"wait.request"})};
  ExecutionLimits limits;
  limits.max_wait_ticks = 3;
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(start_scenario(fixture, simulation, store, grants, limits, runtime, true));

  EntityId actor;
  TEST_OK(simulation.create_entity(actor));
  TEST_OK(simulation.set_entity_payload(actor, EntityPayload{9, 90}));
  ContextId actor_context = 0;
  TEST_ERROR(runtime->submit("go_actor", std::nullopt, actor_context), ErrorCategory::refused, "event.actor_required");
  TEST_ERROR(runtime->submit("go_campaign", actor, actor_context), ErrorCategory::refused, "event.actor_not_allowed");
  TEST_ERROR(runtime->submit("missing", std::nullopt, actor_context), ErrorCategory::refused, "event.unknown_trigger");

  ct::sim::EntityStore foreign_store;
  EntityId foreign_actor;
  TEST_OK(foreign_store.create(foreign_actor));
  TEST_ERROR(runtime->submit("go_actor", foreign_actor, actor_context), ErrorCategory::validation,
             "event.invalid_actor");

  TEST_OK(runtime->submit("go_actor", actor, actor_context));
  TEST_CHECK(actor_context == 1u);
  TEST_OK(simulation.advance_tick());
  const std::optional<EventContextInfo> waiting = info_for(*runtime, actor_context);
  TEST_CHECK(waiting.has_value());
  TEST_CHECK(waiting->state == ContextState::waiting);
  TEST_CHECK(waiting->wait_deadline == 2u);
  TEST_CHECK(waiting->resumes == 1u);
  TEST_CHECK(waiting->created_tick == 0u);
  TEST_CHECK(waiting->has_actor);
  TEST_CHECK(waiting->actor == actor);
  TEST_CHECK(waiting->trigger == "go_actor");
  TEST_CHECK(waiting->source_path == "scripts/waiter.luau");
  TEST_CHECK(waiting->entry == "entry");
  TEST_CHECK(waiting->nesting_depth == 0u);
  TEST_CHECK(waiting->capabilities == 63u);
  TEST_CHECK(waiting->safepoints_total > 0u);
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, actor_context)->state == ContextState::waiting);
  TEST_OK(simulation.advance_tick());
  const std::optional<EventContextInfo> completed = info_for(*runtime, actor_context);
  TEST_CHECK(completed.has_value());
  TEST_CHECK(completed->state == ContextState::completed);
  TEST_CHECK(completed->resumes == 2u);
  TEST_CHECK(completed->wait_deadline == 0u);
  TEST_CHECK(completed->host_calls == 9u);
  TEST_CHECK(completed->diagnostic_code.empty());
  TEST_CHECK(store.flags[id(kFlag)]);
  TEST_CHECK(store.counters[id(kCounter)] >= 97 && store.counters[id(kCounter)] <= 101);
  TEST_CHECK(simulation.current_tick() == 3u);
  TEST_CHECK(trace_contains(simulation, TraceEventKind::context_waiting, "go_actor"));
  TEST_CHECK(trace_contains(simulation, TraceEventKind::context_resumed, "go_actor"));
  TEST_CHECK(trace_contains(simulation, TraceEventKind::event_completed, "go_actor"));
  TEST_CHECK(trace_contains(simulation, TraceEventKind::host_operation, "counter:test.m5:campaign.counter/supplies"));

  store.flags[id(kFlag)] = false;
  ContextId zero_context = 0;
  TEST_OK(runtime->submit("zero_wait", std::nullopt, zero_context));
  TEST_OK(simulation.advance_tick());
  const std::optional<EventContextInfo> zero_done = info_for(*runtime, zero_context);
  TEST_CHECK(zero_done.has_value());
  TEST_CHECK(zero_done->state == ContextState::completed);
  TEST_CHECK(zero_done->resumes == 1u);
  TEST_CHECK(store.flags[id(kFlag)]);

  ContextId neg_context = 0;
  ContextId frac_context = 0;
  ContextId huge_context = 0;
  ContextId inner_context = 0;
  TEST_OK(runtime->submit("neg_wait", std::nullopt, neg_context));
  TEST_OK(runtime->submit("frac_wait", std::nullopt, frac_context));
  TEST_OK(runtime->submit("huge_wait", std::nullopt, huge_context));
  TEST_OK(runtime->submit("inner_wait", std::nullopt, inner_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, neg_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, neg_context)->diagnostic_code == "script.invalid_wait");
  TEST_CHECK(info_for(*runtime, frac_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, frac_context)->diagnostic_code == "script.invalid_argument");
  TEST_CHECK(info_for(*runtime, huge_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, huge_context)->diagnostic_code == "script.invalid_wait");
  TEST_CHECK(info_for(*runtime, inner_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, inner_context)->diagnostic_code == "script.invalid_yield");
  TEST_CHECK(info_for(*runtime, inner_context)->diagnostic_line > 0u);
  TEST_CHECK(info_for(*runtime, actor_context)->state == ContextState::completed);
  return true;
}

bool test_scheduling_fairness_and_nesting()
{
  const Fixture scheduling =
    make_fixture({ScriptSpec{"wait2",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.wait(2)
end
)LUAU",
                             {"wait.request"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"simple",
                             "entry",
                             "",
                             R"LUAU(function entry()
end
)LUAU",
                             {},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"wait_ev", "wait_ev", "wait2", false}, EventSpec{"simple", "simple", "simple", false},
                  EventSpec{"simple_c", "simple_c", "simple", false}});
  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {grant("wait2", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(scheduling, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextId wait_context = 0;
    ContextId simple_context = 0;
    TEST_OK(runtime->submit("wait_ev", std::nullopt, wait_context));
    TEST_OK(runtime->submit("simple", std::nullopt, simple_context));
    TEST_OK(simulation.advance_tick());
    std::vector<std::string> resumed_labels;
    for (const TraceEvent& event : simulation.trace())
      if (event.kind == TraceEventKind::context_resumed)
        resumed_labels.push_back(event.label);
    TEST_CHECK(resumed_labels.size() == 2u);
    TEST_CHECK(resumed_labels[0] == "wait_ev");
    TEST_CHECK(resumed_labels[1] == "simple");
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, wait_context)->state == ContextState::waiting);
    TEST_OK(simulation.clear_trace());
    ContextId third_context = 0;
    TEST_OK(runtime->submit("simple_c", std::nullopt, third_context));
    TEST_OK(simulation.advance_tick());
    resumed_labels.clear();
    for (const TraceEvent& event : simulation.trace())
      if (event.kind == TraceEventKind::context_resumed)
        resumed_labels.push_back(event.label);
    TEST_CHECK(resumed_labels.size() == 2u);
    TEST_CHECK(resumed_labels[0] == "simple_c");
    TEST_CHECK(resumed_labels[1] == "wait_ev");
    TEST_CHECK(info_for(*runtime, wait_context)->state == ContextState::completed);
    TEST_CHECK(info_for(*runtime, wait_context)->resumes == 2u);
  }

  {
    const Fixture marker = make_fixture({ScriptSpec{"marker",
                                                    "entry",
                                                    "",
                                                    R"LUAU(function entry()
end
)LUAU",
                                                    {},
                                                    ct::content::kScriptHostApiVersion}},
                                        {EventSpec{"mark", "mark", "marker", false}});
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_resumes_per_tick = 1;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(marker, simulation, store, {}, limits, runtime, true));
    ContextId first = 0;
    ContextId second = 0;
    ContextId third = 0;
    TEST_OK(runtime->submit("mark", std::nullopt, first));
    TEST_OK(runtime->submit("mark", std::nullopt, second));
    TEST_OK(runtime->submit("mark", std::nullopt, third));
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, first)->state == ContextState::completed);
    TEST_CHECK(info_for(*runtime, second)->state == ContextState::queued);
    TEST_CHECK(info_for(*runtime, third)->state == ContextState::queued);
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, second)->state == ContextState::completed);
    TEST_CHECK(info_for(*runtime, third)->state == ContextState::queued);
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, third)->state == ContextState::completed);
  }

  const Fixture nested =
    make_fixture({ScriptSpec{"parent",
                             "entry",
                             "",
                             R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.emit("child")
  host.set_flag(flag_id, true)
end
)LUAU",
                             {"event.emit", "state.write"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"child",
                             "entry",
                             "",
                             R"LUAU(local flag_id = "test.m5:campaign.flag/second"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                             {"state.write"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"child_wait",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.wait(1)
end
)LUAU",
                             {"wait.request"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"parent_actor",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.emit("actor_child")
end
)LUAU",
                             {"event.emit"},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"parent", "parent", "parent", false}, EventSpec{"child", "child", "child", false},
                  EventSpec{"actor_child", "actor_child", "child_wait", true},
                  EventSpec{"parent_actor", "parent_actor", "parent_actor", false}});
  {
    Simulation simulation;
    HostStore store;
    store.flags[id(kFlag)] = false;
    store.flags[id(kSecondFlag)] = false;
    const std::vector<CapabilityGrant> grants = {grant("parent", {"event.emit", "state.write"}),
                                                 grant("child", {"state.write"}), grant("child_wait", {"wait.request"}),
                                                 grant("parent_actor", {"event.emit"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(nested, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextId parent_context = 0;
    TEST_OK(runtime->submit("parent", std::nullopt, parent_context));
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, parent_context)->state == ContextState::completed);
    TEST_CHECK(store.flags[id(kFlag)]);
    TEST_CHECK(store.flags[id(kSecondFlag)]);
    TEST_CHECK(runtime->contexts().size() == 2u);
    const EventContextInfo child_info = runtime->contexts()[1];
    TEST_CHECK(child_info.trigger == "child");
    TEST_CHECK(child_info.nesting_depth == 1u);
    TEST_CHECK(child_info.created_tick == 0u);
    TEST_CHECK(child_info.state == ContextState::completed);
    TEST_CHECK(trace_contains(simulation, TraceEventKind::invocation_queued, "child"));
  }

  const Fixture chain = make_fixture({ScriptSpec{"parent",
                                                 "entry",
                                                 "",
                                                 R"LUAU(function entry()
  host.emit("child_chain")
end
)LUAU",
                                                 {"event.emit"},
                                                 ct::content::kScriptHostApiVersion},
                                      ScriptSpec{"child",
                                                 "entry",
                                                 "",
                                                 R"LUAU(function entry()
  host.emit("grandchild")
end
)LUAU",
                                                 {"event.emit"},
                                                 ct::content::kScriptHostApiVersion},
                                      ScriptSpec{"grandchild",
                                                 "entry",
                                                 "",
                                                 R"LUAU(function entry()
end
)LUAU",
                                                 {},
                                                 ct::content::kScriptHostApiVersion}},
                                     {EventSpec{"chain_parent", "chain_parent", "parent", false},
                                      EventSpec{"chain_child", "child_chain", "child", false},
                                      EventSpec{"chain_grandchild", "grandchild", "grandchild", false}});
  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {grant("parent", {"event.emit"}), grant("child", {"event.emit"})};
    ExecutionLimits limits;
    limits.max_nesting_depth = 1;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(chain, simulation, store, grants, limits, runtime, true));
    ContextId parent_context = 0;
    TEST_OK(runtime->submit("chain_parent", std::nullopt, parent_context));
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, parent_context)->state == ContextState::completed);
    TEST_CHECK(runtime->contexts().size() == 2u);
    const EventContextInfo child_info = runtime->contexts()[1];
    TEST_CHECK(child_info.trigger == "child_chain");
    TEST_CHECK(child_info.state == ContextState::failed);
    TEST_CHECK(child_info.diagnostic_code == "script.nesting_budget_exhausted");
    TEST_CHECK(child_info.nesting_depth == 1u);
    TEST_CHECK(trace_contains(simulation, TraceEventKind::budget_exhausted, "nesting_depth"));
  }

  {
    Simulation simulation;
    HostStore store;
    const std::vector<CapabilityGrant> grants = {grant("parent_actor", {"event.emit"}),
                                                 grant("child_wait", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(nested, simulation, store, grants, ExecutionLimits{}, runtime));
    ContextId parent_context = 0;
    TEST_OK(runtime->submit("parent_actor", std::nullopt, parent_context));
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, parent_context)->state == ContextState::failed);
    TEST_CHECK(info_for(*runtime, parent_context)->diagnostic_code == "event.actor_required");
  }
  return true;
}

bool test_capability_sandbox_and_cross_session()
{
  const Fixture capability_fixture =
    make_fixture({ScriptSpec{"blocked",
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
                             ct::content::kScriptHostApiVersion},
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
                             ct::content::kScriptHostApiVersion},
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
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"self_grant",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.time()
end
)LUAU",
                             {},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"unknown_counter",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.set_counter("test.m5:campaign.counter/missing", 1)
end
)LUAU",
                             {"state.write"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"unknown_emit",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.emit("missing")
end
)LUAU",
                             {"event.emit"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"not_actor",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.actor()
end
)LUAU",
                             {"actor.inspect"},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"blocked_cap", "blocked_cap", "blocked", false},
                  EventSpec{"readonly_host", "readonly_host", "readonly", false},
                  EventSpec{"sandbox_probe", "sandbox_probe", "sandbox", false},
                  EventSpec{"self_grant", "self_grant", "self_grant", false},
                  EventSpec{"unknown_counter", "unknown_counter", "unknown_counter", false},
                  EventSpec{"unknown_emit", "unknown_emit", "unknown_emit", false},
                  EventSpec{"not_actor", "not_actor", "not_actor", false}});
  Simulation simulation;
  HostStore store;
  store.counters[id(kCounter)] = 1;
  store.flags[id(kFlag)] = false;
  const std::vector<CapabilityGrant> grants = {
    grant("blocked", {"state.write"}),         grant("readonly", {"state.write"}),
    grant("sandbox", {"state.write"}),         grant("self_grant", {"state.write"}),
    grant("unknown_counter", {"state.write"}), grant("unknown_emit", {"event.emit"}),
    grant("not_actor", {"actor.inspect"})};
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(start_scenario(capability_fixture, simulation, store, grants, ExecutionLimits{}, runtime, true));

  ContextId blocked_context = 0;
  TEST_OK(runtime->submit("blocked_cap", std::nullopt, blocked_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, blocked_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, blocked_context)->diagnostic_code == "capability.denied");
  TEST_CHECK(info_for(*runtime, blocked_context)->diagnostic_line == 3u);
  TEST_CHECK(info_for(*runtime, blocked_context)->capabilities ==
             ct::scripting::capability_bit(Capability::state_write));
  TEST_CHECK(!store.flags[id(kFlag)]);
  TEST_CHECK(trace_contains(simulation, TraceEventKind::capability_denied, "capability:state.read"));

  ContextId readonly_context = 0;
  TEST_OK(runtime->submit("readonly_host", std::nullopt, readonly_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, readonly_context)->state == ContextState::completed);
  TEST_CHECK(!store.flags[id(kFlag)]);

  ContextId sandbox_context = 0;
  TEST_OK(runtime->submit("sandbox_probe", std::nullopt, sandbox_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, sandbox_context)->state == ContextState::completed);
  TEST_CHECK(store.flags[id(kFlag)]);

  ContextId self_grant_context = 0;
  TEST_OK(runtime->submit("self_grant", std::nullopt, self_grant_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, self_grant_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, self_grant_context)->diagnostic_code == "capability.denied");
  TEST_CHECK(info_for(*runtime, self_grant_context)->capabilities == 0u);

  ContextId unknown_counter_context = 0;
  ContextId unknown_emit_context = 0;
  ContextId not_actor_context = 0;
  TEST_OK(runtime->submit("unknown_counter", std::nullopt, unknown_counter_context));
  TEST_OK(runtime->submit("unknown_emit", std::nullopt, unknown_emit_context));
  TEST_OK(runtime->submit("not_actor", std::nullopt, not_actor_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, unknown_counter_context)->diagnostic_code == "campaign.unknown_counter");
  TEST_CHECK(info_for(*runtime, unknown_emit_context)->diagnostic_code == "event.unknown_trigger");
  TEST_CHECK(info_for(*runtime, not_actor_context)->diagnostic_code == "actor.not_scoped");

  const Fixture cross = make_fixture({ScriptSpec{"mutator",
                                                 "entry",
                                                 "",
                                                 R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                                                 {"state.write"},
                                                 ct::content::kScriptHostApiVersion}},
                                     {EventSpec{"mutate", "mutate", "mutator", false}});
  Simulation first_simulation;
  Simulation second_simulation;
  HostStore first_store;
  HostStore second_store;
  first_store.flags[id(kFlag)] = false;
  second_store.flags[id(kFlag)] = false;
  const std::vector<CapabilityGrant> mutate_grants = {grant("mutator", {"state.write"})};
  std::unique_ptr<EventRuntime> first_runtime;
  std::unique_ptr<EventRuntime> second_runtime;
  TEST_CHECK(start_scenario(cross, first_simulation, first_store, mutate_grants, ExecutionLimits{}, first_runtime));
  TEST_CHECK(start_scenario(cross, second_simulation, second_store, mutate_grants, ExecutionLimits{}, second_runtime));
  TEST_CHECK(first_runtime.get() != second_runtime.get());
  ContextId first_context = 0;
  TEST_OK(first_runtime->submit("mutate", std::nullopt, first_context));
  TEST_OK(first_simulation.advance_tick());
  TEST_CHECK(first_store.flags[id(kFlag)]);
  TEST_CHECK(!second_store.flags[id(kFlag)]);
  TEST_CHECK(second_simulation.current_tick() == 0u);
  first_runtime.reset();
  ContextId second_context = 0;
  TEST_OK(second_runtime->submit("mutate", std::nullopt, second_context));
  TEST_OK(second_simulation.advance_tick());
  TEST_CHECK(second_store.flags[id(kFlag)]);
  TEST_CHECK(info_for(*second_runtime, second_context)->state == ContextState::completed);
  return true;
}

bool test_budgets_and_diagnostics()
{
  const Fixture step_fixture = make_fixture({ScriptSpec{"spin",
                                                        "entry",
                                                        "",
                                                        R"LUAU(function entry()
  while true do end
end
)LUAU",
                                                        {},
                                                        ct::content::kScriptHostApiVersion}},
                                            {EventSpec{"spin", "spin", "spin", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_safepoints_per_resume = 300;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(step_fixture, simulation, store, {}, limits, runtime, true));
    ContextId spin_context = 0;
    TEST_OK(runtime->submit("spin", std::nullopt, spin_context));
    TEST_OK(simulation.advance_tick());
    const std::optional<EventContextInfo> info = info_for(*runtime, spin_context);
    TEST_CHECK(info.has_value());
    TEST_CHECK(info->state == ContextState::failed);
    TEST_CHECK(info->diagnostic_code == "script.step_budget_exhausted");
    TEST_CHECK(info->safepoints_total > 0u);
    TEST_CHECK(trace_contains(simulation, TraceEventKind::budget_exhausted, "safepoints"));
  }

  const Fixture yield_fixture = make_fixture({ScriptSpec{"yielder",
                                                         "entry",
                                                         "",
                                                         R"LUAU(function entry()
  for i = 1, 100 do
    host.wait(1)
  end
end
)LUAU",
                                                         {"wait.request"},
                                                         ct::content::kScriptHostApiVersion}},
                                             {EventSpec{"yield", "yield", "yielder", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_safepoints_total = 30;
    const std::vector<CapabilityGrant> grants = {grant("yielder", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(yield_fixture, simulation, store, grants, limits, runtime));
    ContextId yield_context = 0;
    TEST_OK(runtime->submit("yield", std::nullopt, yield_context));
    bool terminal = false;
    for (int step = 0; step < 60 && !terminal; ++step)
    {
      TEST_OK(simulation.advance_tick());
      const std::optional<EventContextInfo> info = info_for(*runtime, yield_context);
      TEST_CHECK(info.has_value());
      terminal = info->state == ContextState::failed || info->state == ContextState::completed;
    }
    TEST_CHECK(terminal);
    const std::optional<EventContextInfo> info = info_for(*runtime, yield_context);
    TEST_CHECK(info->state == ContextState::failed);
    TEST_CHECK(info->diagnostic_code == "script.step_budget_exhausted");
    TEST_CHECK(info->resumes < 100u);
  }

  const Fixture host_call_fixture = make_fixture({ScriptSpec{"caller",
                                                             "entry",
                                                             "",
                                                             R"LUAU(function entry()
  for i = 1, 50 do
    host.time()
  end
end
)LUAU",
                                                             {"time.read"},
                                                             ct::content::kScriptHostApiVersion}},
                                                 {EventSpec{"call", "call", "caller", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_host_calls = 4;
    const std::vector<CapabilityGrant> grants = {grant("caller", {"time.read"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(host_call_fixture, simulation, store, grants, limits, runtime, true));
    ContextId call_context = 0;
    TEST_OK(runtime->submit("call", std::nullopt, call_context));
    TEST_OK(simulation.advance_tick());
    const std::optional<EventContextInfo> info = info_for(*runtime, call_context);
    TEST_CHECK(info->state == ContextState::failed);
    TEST_CHECK(info->diagnostic_code == "script.host_call_budget_exhausted");
    TEST_CHECK(info->host_calls == 4u);
    TEST_CHECK(trace_contains(simulation, TraceEventKind::budget_exhausted, "host_calls"));
  }

  const Fixture marker = make_fixture(
    {ScriptSpec{"marker",
                "entry",
                "",
                R"LUAU(function entry()
end
)LUAU",
                {},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"long_error",
                "entry",
                "",
                R"LUAU(function entry()
  local text = string.rep("x", 500)
  error(text)
end
)LUAU",
                {},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"parent_emit",
                "entry",
                "",
                R"LUAU(function entry()
  host.emit("mark")
end
)LUAU",
                {"event.emit"},
                ct::content::kScriptHostApiVersion}},
    {EventSpec{"mark", "mark", "marker", false}, EventSpec{"long_error", "long_error", "long_error", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_contexts = 2;
    limits.max_diagnostic_length = 32;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(marker, simulation, store, {}, limits, runtime));
    ContextId first = 0;
    ContextId second = 0;
    ContextId refused = 0;
    TEST_OK(runtime->submit("mark", std::nullopt, first));
    TEST_OK(runtime->submit("mark", std::nullopt, second));
    TEST_ERROR(runtime->submit("mark", std::nullopt, refused), ErrorCategory::resource_exhausted,
               "script.context_limit_exceeded");
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(runtime->contexts().size() == 2u);
    ContextId third = 0;
    TEST_OK(runtime->submit("mark", std::nullopt, third));
    TEST_CHECK(runtime->contexts().size() == 2u);
    TEST_CHECK(runtime->contexts()[0].id == second);
    TEST_CHECK(runtime->contexts()[1].id == third);
    TEST_CHECK(!runtime->context(1).has_value());

    ContextId error_context = 0;
    TEST_OK(runtime->submit("long_error", std::nullopt, error_context));
    TEST_OK(simulation.advance_tick());
    const std::optional<EventContextInfo> error_info = info_for(*runtime, error_context);
    TEST_CHECK(error_info->state == ContextState::failed);
    TEST_CHECK(error_info->diagnostic_code == "script.runtime_error");
    TEST_CHECK(error_info->diagnostic_message.size() <= limits.max_diagnostic_length);
    TEST_CHECK(error_info->diagnostic_line == 3u);
  }

  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_memory_bytes = 2u * 1024u * 1024u;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(step_fixture, simulation, store, {}, limits, runtime));
    TEST_CHECK(runtime->vm_memory_bytes() < limits.max_memory_bytes);
  }
  const Fixture memory_fixture =
    make_fixture({ScriptSpec{"allocate",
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
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"mark",
                             "entry",
                             "",
                             R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                             {"state.write"},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"allocate", "allocate", "allocate", false}, EventSpec{"mark", "mark", "mark", false}});
  {
    Simulation simulation;
    HostStore store;
    store.flags[id(kFlag)] = false;
    ExecutionLimits limits;
    limits.max_memory_bytes = 2u * 1024u * 1024u;
    const std::vector<CapabilityGrant> grants = {grant("mark", {"state.write"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(memory_fixture, simulation, store, grants, limits, runtime, true));
    ContextId hog_context = 0;
    ContextId mark_context = 0;
    TEST_OK(runtime->submit("allocate", std::nullopt, hog_context));
    TEST_OK(runtime->submit("mark", std::nullopt, mark_context));
    TEST_OK(simulation.advance_tick());
    const std::optional<EventContextInfo> hog_info = info_for(*runtime, hog_context);
    TEST_CHECK(hog_info->state == ContextState::failed);
    TEST_CHECK(hog_info->diagnostic_code == "script.memory_budget_exhausted");
    TEST_CHECK(info_for(*runtime, mark_context)->state == ContextState::completed);
    TEST_CHECK(store.flags[id(kFlag)]);
    TEST_CHECK(runtime->vm_peak_memory_bytes() <= limits.max_memory_bytes);
  }
  return true;
}

bool test_failure_isolation_cancellation_and_invalidation()
{
  const Fixture fixture = make_fixture(
    {ScriptSpec{"crash",
                "entry",
                "",
                R"LUAU(function entry()
  error("controlled crash")
end
)LUAU",
                {},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"okflag",
                "entry",
                "",
                R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                {"state.write"},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"waitlong",
                "entry",
                "",
                R"LUAU(function entry()
  host.wait(10)
end
)LUAU",
                {"wait.request"},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"yieldbad",
                "entry",
                "",
                R"LUAU(function entry()
  coroutine.yield()
end
)LUAU",
                {"wait.request"},
                ct::content::kScriptHostApiVersion},
     ScriptSpec{"childcrash",
                "entry",
                "",
                R"LUAU(function entry()
  error("child crash")
end
)LUAU",
                {},
                ct::content::kScriptHostApiVersion},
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
                ct::content::kScriptHostApiVersion}},
    {EventSpec{"crash", "crash", "crash", false}, EventSpec{"okflag", "okflag", "okflag", false},
     EventSpec{"wait_ev", "wait_ev", "waitlong", false}, EventSpec{"wait_actor", "wait_actor", "waitlong", true},
     EventSpec{"yieldbad", "yieldbad", "yieldbad", false}, EventSpec{"parent", "parent", "parent", false},
     EventSpec{"child_crash", "child_crash", "childcrash", false}});
  Simulation simulation;
  HostStore store;
  store.flags[id(kFlag)] = false;
  const std::vector<CapabilityGrant> grants = {grant("okflag", {"state.write"}), grant("waitlong", {"wait.request"}),
                                               grant("yieldbad", {"wait.request"}),
                                               grant("parent", {"event.emit", "state.write"})};
  std::unique_ptr<EventRuntime> runtime;
  TEST_CHECK(start_scenario(fixture, simulation, store, grants, ExecutionLimits{}, runtime, true));

  ContextId crash_context = 0;
  ContextId ok_context = 0;
  TEST_OK(runtime->submit("crash", std::nullopt, crash_context));
  TEST_OK(runtime->submit("okflag", std::nullopt, ok_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, crash_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, crash_context)->diagnostic_code == "script.runtime_error");
  TEST_CHECK(info_for(*runtime, crash_context)->diagnostic_line == 2u);
  TEST_CHECK(info_for(*runtime, ok_context)->state == ContextState::completed);
  TEST_CHECK(store.flags[id(kFlag)]);
  TEST_CHECK(trace_contains(simulation, TraceEventKind::event_failed, "crash:script.runtime_error"));
  TEST_CHECK(trace_contains(simulation, TraceEventKind::event_completed, "okflag"));

  store.flags[id(kFlag)] = false;
  ContextId parent_context = 0;
  TEST_OK(runtime->submit("parent", std::nullopt, parent_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, parent_context)->state == ContextState::completed);
  TEST_CHECK(store.flags[id(kFlag)]);
  TEST_CHECK(runtime->contexts().size() == 4u);
  const EventContextInfo child_info = runtime->contexts()[3];
  TEST_CHECK(child_info.trigger == "child_crash");
  TEST_CHECK(child_info.state == ContextState::failed);
  TEST_CHECK(child_info.diagnostic_code == "script.runtime_error");
  TEST_CHECK(child_info.nesting_depth == 1u);

  ContextId yield_context = 0;
  TEST_OK(runtime->submit("yieldbad", std::nullopt, yield_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, yield_context)->state == ContextState::failed);
  TEST_CHECK(info_for(*runtime, yield_context)->diagnostic_code == "script.invalid_yield");

  ContextId wait_context = 0;
  TEST_OK(runtime->submit("wait_ev", std::nullopt, wait_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, wait_context)->state == ContextState::waiting);
  TEST_OK(runtime->cancel(wait_context));
  TEST_CHECK(info_for(*runtime, wait_context)->state == ContextState::cancelled);
  TEST_CHECK(info_for(*runtime, wait_context)->diagnostic_code == "event.cancelled");
  TEST_ERROR(runtime->cancel(wait_context), ErrorCategory::refused, "event.context_terminal");
  TEST_ERROR(runtime->cancel(9999), ErrorCategory::validation, "event.invalid_context");
  for (int step = 0; step < 12; ++step)
    TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, wait_context)->state == ContextState::cancelled);
  TEST_CHECK(info_for(*runtime, wait_context)->resumes == 1u);
  TEST_CHECK(trace_contains(simulation, TraceEventKind::event_cancelled, "wait_ev:event.cancelled"));

  EntityId actor;
  TEST_OK(simulation.create_entity(actor));
  TEST_OK(simulation.set_entity_payload(actor, EntityPayload{3, 30}));
  ContextId actor_context = 0;
  TEST_OK(runtime->submit("wait_actor", actor, actor_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, actor_context)->state == ContextState::waiting);
  TEST_OK(simulation.destroy_entity(actor));
  TEST_CHECK(runtime->invalidate_actor(actor) == 1u);
  TEST_CHECK(info_for(*runtime, actor_context)->state == ContextState::invalidated);
  TEST_CHECK(info_for(*runtime, actor_context)->diagnostic_code == "actor.invalidated");
  TEST_ERROR(runtime->submit("wait_actor", actor, actor_context), ErrorCategory::validation, "event.invalid_actor");
  TEST_CHECK(trace_contains(simulation, TraceEventKind::context_invalidated, "wait_actor:actor.invalidated"));

  EntityId second_actor;
  TEST_OK(simulation.create_entity(second_actor));
  TEST_OK(simulation.set_entity_payload(second_actor, EntityPayload{4, 40}));
  ContextId auto_context = 0;
  TEST_OK(runtime->submit("wait_actor", second_actor, auto_context));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, auto_context)->state == ContextState::waiting);
  TEST_OK(simulation.destroy_entity(second_actor));
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, auto_context)->state == ContextState::invalidated);
  TEST_CHECK(info_for(*runtime, auto_context)->diagnostic_code == "actor.invalidated");

  ContextId live_context = 0;
  TEST_OK(runtime->submit("okflag", std::nullopt, live_context));
  TEST_CHECK(runtime->invalidate_all("session.terminated", "Session terminated") >= 1u);
  TEST_CHECK(info_for(*runtime, live_context)->state == ContextState::invalidated);
  TEST_CHECK(info_for(*runtime, live_context)->diagnostic_code == "session.terminated");
  TEST_OK(simulation.advance_tick());
  TEST_CHECK(info_for(*runtime, live_context)->state == ContextState::invalidated);
  return true;
}

bool test_runtime_cleanup_exceptions_and_shared_heap()
{
  const Fixture cleanup_fixture = make_fixture({ScriptSpec{"simple",
                                                           "entry",
                                                           "",
                                                           R"LUAU(function entry()
end
)LUAU",
                                                           {},
                                                           ct::content::kScriptHostApiVersion}},
                                               {EventSpec{"simple", "simple", "simple", false}});
  {
    Simulation simulation;
    HostStore store;
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(cleanup_fixture, simulation, store, {}, ExecutionLimits{}, runtime));
    ContextId context = 0;
    TEST_OK(runtime->submit("simple", std::nullopt, context));
    runtime.reset();
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(simulation.current_tick() == 1u);
  }

  const Fixture exception_fixture =
    make_fixture({ScriptSpec{"thrower",
                             "entry",
                             "",
                             R"LUAU(function entry()
  host.counter("test.m5:campaign.counter/supplies")
end
)LUAU",
                             {"state.read"},
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"mark",
                             "entry",
                             "",
                             R"LUAU(local flag_id = "test.m5:campaign.flag/marker"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                             {"state.write"},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"throw_ev", "throw_ev", "thrower", false}, EventSpec{"mark", "mark", "mark", false}});
  {
    Simulation simulation;
    HostStore store;
    store.counters[id(kCounter)] = 7;
    store.flags[id(kFlag)] = false;
    store.throw_on_read_counter = true;
    const std::vector<CapabilityGrant> grants = {grant("thrower", {"state.read"}), grant("mark", {"state.write"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(exception_fixture, simulation, store, grants, ExecutionLimits{}, runtime, true));
    ContextId throw_context = 0;
    ContextId mark_context = 0;
    TEST_OK(runtime->submit("throw_ev", std::nullopt, throw_context));
    TEST_OK(runtime->submit("mark", std::nullopt, mark_context));
    TEST_OK(simulation.advance_tick());
    const std::optional<EventContextInfo> throw_info = info_for(*runtime, throw_context);
    TEST_CHECK(throw_info->state == ContextState::failed);
    TEST_CHECK(throw_info->diagnostic_code == "script.runtime_error");
    TEST_CHECK(throw_info->host_calls == 1u);
    TEST_CHECK(info_for(*runtime, mark_context)->state == ContextState::completed);
    TEST_CHECK(store.flags[id(kFlag)]);
    TEST_CHECK(runtime->vm_memory_bytes() <= runtime->limits().max_memory_bytes);
  }

  const Fixture memory_fixture =
    make_fixture({ScriptSpec{"retain",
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
                             ct::content::kScriptHostApiVersion},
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
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"retain", "retain", "retain", false}, EventSpec{"large", "large", "large", false}});
  {
    Simulation simulation;
    HostStore store;
    ExecutionLimits limits;
    limits.max_memory_bytes = 4u * 1024u * 1024u;
    const std::vector<CapabilityGrant> grants = {grant("retain", {"wait.request"})};
    std::unique_ptr<EventRuntime> runtime;
    TEST_CHECK(start_scenario(memory_fixture, simulation, store, grants, limits, runtime, true));
    ContextId retain_context = 0;
    ContextId large_context = 0;
    TEST_OK(runtime->submit("retain", std::nullopt, retain_context));
    TEST_OK(runtime->submit("large", std::nullopt, large_context));
    TEST_OK(simulation.advance_tick());
    TEST_CHECK(info_for(*runtime, retain_context)->state == ContextState::waiting);
    const std::optional<EventContextInfo> large_info = info_for(*runtime, large_context);
    TEST_CHECK(large_info->state == ContextState::failed);
    TEST_CHECK(large_info->diagnostic_code == "script.memory_budget_exhausted");
    TEST_CHECK(trace_contains(simulation, TraceEventKind::budget_exhausted, "memory"));
    TEST_CHECK(runtime->vm_peak_memory_bytes() <= limits.max_memory_bytes);
    TEST_OK(runtime->cancel(retain_context));
    TEST_CHECK(info_for(*runtime, retain_context)->state == ContextState::cancelled);
  }
  return true;
}

bool test_determinism_tracing_and_capability_tokens()
{
  TEST_CHECK(std::string_view(ct::scripting::to_string(Capability::time_read)) == "time.read");
  TEST_CHECK(std::string_view(ct::scripting::to_string(Capability::event_emit)) == "event.emit");
  TEST_CHECK(ct::scripting::capability_from_token("state.write").has_value());
  TEST_CHECK(ct::scripting::capability_from_token("rng.draw") == Capability::rng_draw);
  TEST_CHECK(!ct::scripting::capability_from_token("magic.read").has_value());
  TEST_CHECK(ct::scripting::capability_bit(Capability::state_read) == 2u);
  TEST_CHECK(ct::scripting::all_capability_bits() == 2047u);

  const Fixture fixture =
    make_fixture({ScriptSpec{"draw",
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
                             ct::content::kScriptHostApiVersion},
                  ScriptSpec{"simple",
                             "entry",
                             "",
                             R"LUAU(local flag_id = "test.m5:campaign.flag/second"
function entry()
  host.set_flag(flag_id, true)
end
)LUAU",
                             {"state.write"},
                             ct::content::kScriptHostApiVersion}},
                 {EventSpec{"draw", "draw", "draw", false}, EventSpec{"simple", "simple", "simple", false}});
  const std::vector<CapabilityGrant> grants = {grant("draw", {"rng.draw", "state.write", "wait.request"}),
                                               grant("simple", {"state.write"})};

  auto run = [&](std::uint64_t seed, bool trace_enabled, bool reverse_sources, std::string& semantic_text,
                 std::string& trace_text, std::int64_t& counter_value, bool& flag_value,
                 std::uint64_t& simulation_fingerprint) -> bool
  {
    Simulation simulation;
    HostStore store;
    store.counters[id(kCounter)] = 0;
    store.flags[id(kFlag)] = false;
    store.flags[id(kSecondFlag)] = false;
    store.simulation = &simulation;
    if (trace_enabled)
      if (!report_failure("configure_trace", simulation.configure_trace(ct::sim::TraceOptions{true, 4096})))
        return false;
    if (!report_failure("add_rng_stream", simulation.add_rng_stream("campaign", seed)))
      return false;
    std::vector<ScriptSource> sources = fixture.sources;
    if (reverse_sources)
      std::reverse(sources.begin(), sources.end());
    HostCallbacks callbacks = callbacks_for(store);
    std::unique_ptr<EventRuntime> runtime;
    if (!report_failure("EventRuntime::create", EventRuntime::create(*fixture.content, simulation, sources, grants,
                                                                     ExecutionLimits{}, callbacks, runtime)))
      return false;
    if (!report_failure("initialize", simulation.initialize(fixture.content, 0)))
      return false;
    ContextId draw_context = 0;
    ContextId simple_context = 0;
    if (!report_failure("submit draw", runtime->submit("draw", std::nullopt, draw_context)))
      return false;
    if (!report_failure("submit simple", runtime->submit("simple", std::nullopt, simple_context)))
      return false;
    if (!report_failure("advance 1", simulation.advance_tick()))
      return false;
    if (!report_failure("advance 2", simulation.advance_tick()))
      return false;
    const std::optional<EventContextInfo> info = runtime->context(draw_context);
    if (!info.has_value() || info->state != ContextState::completed)
      return false;
    semantic_text.clear();
    runtime->append_semantic_text(semantic_text);
    trace_text = simulation.trace_text();
    counter_value = store.counters[id(kCounter)];
    flag_value = store.flags[id(kFlag)];
    simulation_fingerprint = simulation.state_fingerprint();
    return true;
  };

  std::string first_text;
  std::string first_trace;
  std::int64_t first_counter = 0;
  bool first_flag = false;
  std::uint64_t first_fingerprint = 0;
  std::string second_text;
  std::string second_trace;
  std::int64_t second_counter = 0;
  bool second_flag = false;
  std::uint64_t second_fingerprint = 0;
  TEST_CHECK(run(12345, false, false, first_text, first_trace, first_counter, first_flag, first_fingerprint));
  TEST_CHECK(run(12345, true, true, second_text, second_trace, second_counter, second_flag, second_fingerprint));
  TEST_CHECK(first_text == second_text);
  TEST_CHECK(first_counter == second_counter);
  TEST_CHECK(second_counter > 0);
  TEST_CHECK(first_flag == second_flag);
  TEST_CHECK(first_fingerprint == second_fingerprint);
  TEST_CHECK(first_trace.empty());
  TEST_CHECK(second_trace.find("host_operation") != std::string::npos);
  TEST_CHECK(second_trace.find("random:1000000000") != std::string::npos);
  TEST_CHECK(second_trace.find("context_waiting") != std::string::npos);

  std::string third_text;
  std::string third_trace;
  std::int64_t third_counter = 0;
  bool third_flag = false;
  std::uint64_t third_fingerprint = 0;
  TEST_CHECK(run(54321, false, false, third_text, third_trace, third_counter, third_flag, third_fingerprint));
  TEST_CHECK(third_counter != second_counter);
  TEST_CHECK(third_text != second_text);
  return true;
}

} // namespace

int main()
{
  if (!test_creation_validation_and_compile_errors())
    return 1;
  if (!test_execution_wait_capabilities_and_actor())
    return 1;
  if (!test_scheduling_fairness_and_nesting())
    return 1;
  if (!test_capability_sandbox_and_cross_session())
    return 1;
  if (!test_budgets_and_diagnostics())
    return 1;
  if (!test_failure_isolation_cancellation_and_invalidation())
    return 1;
  if (!test_runtime_cleanup_exceptions_and_shared_heap())
    return 1;
  if (!test_determinism_tracing_and_capability_tokens())
    return 1;
  std::cout << "m5-runtime: all checks passed\n";
  return 0;
}
