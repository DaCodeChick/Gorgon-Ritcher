#pragma once

#include <ct/content/resolved_content.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/status.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Host-managed event execution, Luau embedding, capability enforcement and
/// resource accounting.
namespace ct::scripting
{

/// @brief Stable host API capability tokens.
///
/// Capabilities are declared by script definitions and granted only by trusted host
/// policy. The engine host API version is independent of the Luau compiler or VM version.
enum class Capability : std::uint8_t
{
  /// Read the logical simulation tick.
  time_read,
  /// Read authorized host campaign counters and flags.
  state_read,
  /// Request authorized host campaign counter and flag mutations.
  state_write,
  /// Inspect the live actor subject of an actor-scoped context.
  actor_inspect,
  /// Request deterministic bounded draws from the session campaign RNG stream.
  rng_draw,
  /// Request host-managed logical-tick waits.
  wait_request,
  /// Request host-mediated nested event invocations.
  event_emit,
  /// Read authorized field runtime state through host field operations.
  field_read,
  /// Request authorized field runtime mutations through host field operations.
  field_write,
  /// Emit presentation-only logical signal tokens through the host presentation boundary.
  presentation_emit,
  /// Execute declared pure gameplay rule hooks through a rule runtime.
  rules_hook,
};

/// @brief Bitmask of effective capabilities held by one execution context.
using CapabilityMask = std::uint32_t;

/// @brief Returns the stable host API token for a capability.
/// @param capability Capability to name.
/// @return Static lowercase token such as `"state.read"`.
[[nodiscard]] const char* to_string(Capability capability) noexcept;

/// @brief Resolves a stable host API token to a capability.
/// @param token Capability token.
/// @return Matching capability, or empty for an unknown or malformed token.
[[nodiscard]] std::optional<Capability> capability_from_token(std::string_view token) noexcept;

/// @brief Returns the single-bit mask of a capability.
/// @param capability Capability to convert.
/// @return `1u << static_cast<unsigned>(capability)`.
[[nodiscard]] constexpr CapabilityMask capability_bit(Capability capability) noexcept
{
  return CapabilityMask{1u} << static_cast<unsigned>(capability);
}

/// @brief Returns the complete set of all defined capability bits.
/// @return Mask with every defined capability bit set.
[[nodiscard]] constexpr CapabilityMask all_capability_bits() noexcept
{
  return capability_bit(Capability::time_read) | capability_bit(Capability::state_read) |
         capability_bit(Capability::state_write) | capability_bit(Capability::actor_inspect) |
         capability_bit(Capability::rng_draw) | capability_bit(Capability::wait_request) |
         capability_bit(Capability::event_emit) | capability_bit(Capability::field_read) |
         capability_bit(Capability::field_write) | capability_bit(Capability::presentation_emit) |
         capability_bit(Capability::rules_hook);
}

/// @brief Configurable resource and execution limits for one event runtime.
///
/// Defaults are modern anti-abuse bounds and are not derived from original hardware
/// capacities. Script deadlines and work limits use deterministic logical units: wait
/// deadlines are logical ticks, execution work is counted at Luau interrupt safepoints
/// (not exact bytecode instructions), and memory is measured in bytes in the single
/// shared VM allocation domain of one runtime.
struct ExecutionLimits final
{
  /// Maximum accepted byte length of one referenced Luau source file.
  std::size_t max_source_bytes{64u * 1024u};
  /// Maximum number of referenced script sources accepted by one runtime.
  std::size_t max_source_files{64};
  /// Maximum total bytes of in-memory compiled Luau artifacts across active scripts.
  std::size_t max_compiled_bytes{4u * 1024u * 1024u};
  /// Maximum simultaneously retained execution contexts, including terminal diagnostics.
  std::size_t max_contexts{64};
  /// Maximum context resumes accepted in one logical tick.
  std::size_t max_resumes_per_tick{64};
  /// Maximum nested event invocation depth; top-level events have depth zero.
  std::size_t max_nesting_depth{8};
  /// Maximum Luau interrupt safepoint callbacks counted for one resume.
  std::size_t max_safepoints_per_resume{200000};
  /// Maximum cumulative Luau interrupt safepoint callbacks counted for one context.
  std::size_t max_safepoints_total{2000000};
  /// Maximum capability-authorized host operation invocations attempted per context.
  std::size_t max_host_calls{10000};
  /// Maximum bytes in the shared Luau VM allocation domain of this runtime.
  std::size_t max_memory_bytes{16u * 1024u * 1024u};
  /// Maximum logical ticks accepted by one host wait request.
  std::uint64_t max_wait_ticks{1000000};
  /// Maximum retained bytes of one diagnostic message excerpt.
  std::size_t max_diagnostic_length{256};
};

/// @brief Trusted policy grant of capability tokens to a script content identity.
///
/// A grant is host policy input, not authored content. Effective authority for a context
/// is the intersection of the script definition's declared requested tokens and the
/// matching grant's tokens. Multiple grants for one script identity are combined.
struct CapabilityGrant final
{
  /// Script definition identity receiving the grant.
  content::ContentId script{};
  /// Granted capability tokens; unknown or malformed tokens are rejected at creation.
  std::vector<std::string> capabilities{};
};

/// @brief Borrowed host-state callbacks used by capability-scoped operations.
///
/// All callbacks must be non-null at runtime creation and must remain valid for the
/// runtime lifetime. Calls occur only on the engine thread inside event execution ticks.
/// Callbacks validate model targets and return errors through `core::Status`; capability
/// checks, argument validation and accounting happen in the runtime before a callback.
struct HostCallbacks final
{
  /// Opaque host pointer passed to every callback.
  void* context{nullptr};
  /// Reads one host campaign counter.
  core::Status (*read_counter)(void*, const content::ContentId&, std::int64_t&){nullptr};
  /// Reads one host campaign flag.
  core::Status (*read_flag)(void*, const content::ContentId&, bool&){nullptr};
  /// Writes one host campaign counter value after range validation by the host.
  core::Status (*write_counter)(void*, const content::ContentId&, std::int64_t){nullptr};
  /// Writes one host campaign flag value.
  core::Status (*write_flag)(void*, const content::ContentId&, bool){nullptr};
  /// Reads the live actor subject's synthetic payload when present; sets `has_payload`.
  core::Status (*actor_info)(void*, sim::EntityId, sim::EntityPayload&, bool&){nullptr};
  /// Reads the active field place local name.
  core::Status (*field_place)(void*, std::string&){nullptr};
  /// Reads the active leader coordinates and movement step count.
  core::Status (*field_leader)(void*, std::int32_t&, std::int32_t&, std::uint64_t&){nullptr};
  /// Reads whether an active field object is solid.
  core::Status (*field_object_solid)(void*, std::string_view, bool&){nullptr};
  /// Reads whether a field object is active in the current scene.
  core::Status (*field_object_present)(void*, std::string_view, bool&){nullptr};
  /// Reads whether a field actor is active in the current scene.
  core::Status (*field_actor_present)(void*, std::string_view, bool&){nullptr};
  /// Changes whether an active field object is solid.
  core::Status (*field_set_object_solid)(void*, std::string_view, bool){nullptr};
  /// Records a bounded presentation-only signal token; must not mutate simulation state.
  core::Status (*presentation_emit)(void*, std::string_view){nullptr};
};

/// @brief Monotonic host-owned execution context identifier.
using ContextId = std::uint64_t;

/// @brief Lifecycle state of one host-owned event execution context.
enum class ContextState : std::uint8_t
{
  /// Context is queued for its first execution.
  queued,
  /// Context is currently executing on the engine thread.
  running,
  /// Context is suspended on a host-owned logical-tick wait.
  waiting,
  /// Context completed successfully.
  completed,
  /// Context failed and was isolated; it never resumes.
  failed,
  /// Context was explicitly cancelled by the host; it never resumes.
  cancelled,
  /// Context was invalidated by actor destruction or session termination.
  invalidated,
};

/// @brief Returns the stable lowercase context state name.
/// @param state State to name.
/// @return Static string such as `"waiting"`.
[[nodiscard]] const char* to_string(ContextState state) noexcept;

/// @brief Snapshot-style diagnostic view of one host-owned execution context.
///
/// Values are copies; actor handles are host inspection data and never grant authority.
/// Diagnostic strings are bounded excerpts. Terminal contexts retain no VM thread.
struct EventContextInfo final
{
  /// Monotonic context identity.
  ContextId id{0};
  /// Current lifecycle state.
  ContextState state{ContextState::queued};
  /// Event definition identity.
  content::ContentId event_id{};
  /// Script definition identity.
  content::ContentId script_id{};
  /// Trigger token that created this context.
  std::string trigger{};
  /// Normalized source path of the executed script.
  std::string source_path{};
  /// Entry function path of the executed script.
  std::string entry{};
  /// Whether the context has an actor subject.
  bool has_actor{false};
  /// Actor handle when `has_actor` is true; may have become stale after failure.
  sim::EntityId actor{};
  /// Logical tick at which the invocation was created.
  std::uint64_t created_tick{0};
  /// Logical tick deadline for a wait; zero when not waiting.
  std::uint64_t wait_deadline{0};
  /// Nested invocation depth; top-level events have depth zero.
  std::uint32_t nesting_depth{0};
  /// Effective capability bitmask computed from declaration intersection with policy.
  CapabilityMask capabilities{0};
  /// Number of host-controlled resumes performed.
  std::uint64_t resumes{0};
  /// Cumulative Luau interrupt safepoints counted for this context.
  std::uint64_t safepoints_total{0};
  /// Number of capability-authorized host operation invocations attempted for this
  /// context; includes calls later rejected for argument or host-state errors.
  std::uint64_t host_calls{0};
  /// Bounded diagnostic failure code; empty unless failed, cancelled or invalidated.
  std::string diagnostic_code{};
  /// Bounded diagnostic message excerpt.
  std::string diagnostic_message{};
  /// Source line associated with a failure; zero when unavailable.
  std::uint32_t diagnostic_line{0};
};

/// @brief Owns one session's Luau VM, compiled script artifacts, host-managed event
/// contexts, deterministic scheduling, continuations, capabilities and budgets.
///
/// One instance owns at most one Luau VM and creates it only when created through
/// `create`; no VM is created per tick. Compiled artifacts are produced once from
/// validated source through Luau's embedded compiler and cached in memory. Module
/// top-level setup runs once per context on first resume to build its isolated global
/// environment. All contexts share the single VM allocation domain; memory limits
/// therefore apply to the runtime VM heap and not independently per context, and one
/// context retaining heap objects can reduce memory available to another. All operations
/// are single-threaded and non-reentrant with respect to the owning simulation tick.
class EventRuntime final
{
public:
  EventRuntime(const EventRuntime&) = delete;
  EventRuntime& operator=(const EventRuntime&) = delete;
  EventRuntime(EventRuntime&&) = delete;
  EventRuntime& operator=(EventRuntime&&) = delete;
  /// @brief Destroys the VM, compiled artifacts and all contexts, and disarms the
  /// simulation callback registered by `create`.
  ~EventRuntime();

  /// @brief Validates script content, compiles referenced active scripts once and
  /// registers the host execution system on the owning simulation.
  ///
  /// Fails before publishing a runtime or registering a system when referenced sources
  /// are missing or exceed limits, declared capabilities are unknown or duplicated,
  /// host API versions are unsupported, Luau compilation or top-level module loading
  /// fails, the declared entry function is absent, grants contain unknown tokens, policy
  /// callbacks are null or the VM memory limit cannot cover safe initialization. No event
  /// entry function is executed during construction; each event context executes its
  /// module top-level setup once on first resume to create an isolated environment.
  ///
  /// @param resolved Immutable resolved content retained by reference; must outlive the
  /// runtime.
  /// @param simulation Owning simulation receiving the execution system; must outlive
  /// the runtime.
  /// @param sources Validated source files carried from content ingestion.
  /// @param grants Trusted host capability grants keyed by script identity.
  /// @param limits Resource and execution limits.
  /// @param callbacks Borrowed host-state callbacks.
  /// @param out Receives the runtime only on success; unchanged on error.
  /// @return Status::ok(); validation/`script.invalid_content`, `script.missing_source`,
  /// `script.unknown_capability`, `script.unsupported_host_api`,
  /// `script.diagnostic_limit`, `script.invalid_grant`, compile/load/entry codes;
  /// resource_exhausted/`script.source_limit_exceeded`, `script.compiled_limit_exceeded`,
  /// `script.memory_budget_exhausted`; simulation registration statuses.
  [[nodiscard]] static core::Status create(const content::ResolvedContent& resolved, sim::Simulation& simulation,
                                           const std::vector<content::ScriptSource>& sources,
                                           const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                                           const HostCallbacks& callbacks, std::unique_ptr<EventRuntime>& out);

  /// @brief Validates and queues one top-level event invocation without advancing time.
  /// @param trigger Event trigger token.
  /// @param actor Optional actor handle required by actor-scoped events and refused for
  /// campaign-scoped events.
  /// @param out Receives the new context identity only on success; unchanged on error.
  /// @return Status::ok(); refused/`event.unknown_trigger`, `event.actor_required`,
  /// `event.actor_not_allowed`, `simulation.stopped`; validation/`event.invalid_actor`;
  /// resource_exhausted/`script.context_limit_exceeded`.
  [[nodiscard]] core::Status submit(std::string_view trigger, std::optional<sim::EntityId> actor, ContextId& out);
  /// @brief Cancels a queued, waiting or running context by host request.
  /// @param id Context identity.
  /// @return Status::ok(); validation/`event.invalid_context` for an unknown identity;
  /// refused/`event.context_terminal` for a terminal context.
  [[nodiscard]] core::Status cancel(ContextId id);
  /// @brief Invalidates all non-terminal contexts associated with a destroyed actor.
  /// @param actor Destroyed actor handle.
  /// @return Number of contexts invalidated.
  std::size_t invalidate_actor(sim::EntityId actor);
  /// @brief Invalidates all non-terminal contexts with a bounded diagnostic code.
  /// @param code Diagnostic code such as `"session.terminated"`.
  /// @param message Bounded diagnostic message.
  /// @return Number of contexts invalidated.
  std::size_t invalidate_all(std::string_view code, std::string_view message);
  /// @brief Returns copied inspection views of all retained contexts in identity order.
  [[nodiscard]] std::vector<EventContextInfo> contexts() const;
  /// @brief Returns one context inspection view.
  /// @param id Context identity.
  /// @return Copy of the context view, or empty when the identity is not retained.
  [[nodiscard]] std::optional<EventContextInfo> context(ContextId id) const;
  /// @brief Appends canonical semantic execution state text for session fingerprints.
  ///
  /// Covers context metadata, diagnostics, resource counters and per-context ledger
  /// hashes of authorized host operation arguments/results. Excludes trace data, pointers
  /// and raw actor entity tokens.
  /// @param out Text buffer appended in place.
  void append_semantic_text(std::string& out) const;
  /// @brief Returns the configured limits.
  [[nodiscard]] const ExecutionLimits& limits() const noexcept;
  /// @brief Returns the number of compiled active script artifacts retained in memory.
  [[nodiscard]] std::size_t compiled_script_count() const noexcept;
  /// @brief Returns current allocated bytes in the VM allocation domain.
  [[nodiscard]] std::size_t vm_memory_bytes() const noexcept;
  /// @brief Returns peak allocated bytes observed in the VM allocation domain.
  [[nodiscard]] std::size_t vm_peak_memory_bytes() const noexcept;

private:
  struct Impl;
  explicit EventRuntime(std::unique_ptr<Impl> impl) noexcept;
  std::unique_ptr<Impl> impl_;
};

} // namespace ct::scripting
