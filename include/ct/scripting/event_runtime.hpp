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
namespace CT::Scripting
{

/// @brief Stable host API capability tokens.
///
/// Capabilities are declared by script definitions and granted only by trusted host
/// policy. The engine host API version is independent of the Luau compiler or VM version.
enum class Capability : std::uint8_t
{
  /// Read the logical simulation tick.
  TimeRead,
  /// Read authorized host campaign counters and flags.
  StateRead,
  /// Request authorized host campaign counter and flag mutations.
  StateWrite,
  /// Inspect the live actor subject of an actor-scoped context.
  ActorInspect,
  /// Request deterministic bounded draws from the session campaign RNG stream.
  RNGDraw,
  /// Request host-managed logical-tick waits.
  WaitRequest,
  /// Request host-mediated nested event invocations.
  EventEmit,
  /// Read authorized field runtime state through host field operations.
  FieldRead,
  /// Request authorized field runtime mutations through host field operations.
  FieldWrite,
  /// Emit presentation-only logical signal tokens through the host presentation boundary.
  PresentationEmit,
  /// Execute declared pure gameplay rule hooks through a rule runtime.
  RulesHook,
};

/// @brief Bitmask of effective capabilities held by one execution context.
using CapabilityMask = std::uint32_t;

/// @brief Returns the stable host API token for a capability.
/// @param capability Capability to name.
/// @return Static lowercase token such as `"state.read"`.
[[nodiscard]] const char* ToString(Capability capability) noexcept;

/// @brief Resolves a stable host API token to a capability.
/// @param token Capability token.
/// @return Matching capability, or empty for an unknown or malformed token.
[[nodiscard]] std::optional<Capability> CapabilityFromToken(std::string_view token) noexcept;

/// @brief Returns the single-bit mask of a capability.
/// @param capability Capability to convert.
/// @return `1u << static_cast<unsigned>(capability)`.
[[nodiscard]] constexpr CapabilityMask CapabilityBit(Capability capability) noexcept
{
  return CapabilityMask{1u} << static_cast<unsigned>(capability);
}

/// @brief Returns the complete set of all defined capability bits.
/// @return Mask with every defined capability bit set.
[[nodiscard]] constexpr CapabilityMask AllCapabilityBits() noexcept
{
  return CapabilityBit(Capability::TimeRead) | CapabilityBit(Capability::StateRead) |
         CapabilityBit(Capability::StateWrite) | CapabilityBit(Capability::ActorInspect) |
         CapabilityBit(Capability::RNGDraw) | CapabilityBit(Capability::WaitRequest) |
         CapabilityBit(Capability::EventEmit) | CapabilityBit(Capability::FieldRead) |
         CapabilityBit(Capability::FieldWrite) | CapabilityBit(Capability::PresentationEmit) |
         CapabilityBit(Capability::RulesHook);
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
  std::size_t maxSourceBytes{64u * 1024u};
  /// Maximum number of referenced script sources accepted by one runtime.
  std::size_t maxSourceFiles{64};
  /// Maximum total bytes of in-memory compiled Luau artifacts across active scripts.
  std::size_t maxCompiledBytes{4u * 1024u * 1024u};
  /// Maximum simultaneously retained execution contexts, including terminal diagnostics.
  std::size_t maxContexts{64};
  /// Maximum context resumes accepted in one logical tick.
  std::size_t maxResumesPerTick{64};
  /// Maximum nested event invocation depth; top-level events have depth zero.
  std::size_t maxNestingDepth{8};
  /// Maximum Luau interrupt safepoint callbacks counted for one resume.
  std::size_t maxSafepointsPerResume{200000};
  /// Maximum cumulative Luau interrupt safepoint callbacks counted for one context.
  std::size_t maxSafepointsTotal{2000000};
  /// Maximum capability-authorized host operation invocations attempted per context.
  std::size_t maxHostCalls{10000};
  /// Maximum bytes in the shared Luau VM allocation domain of this runtime.
  std::size_t maxMemoryBytes{16u * 1024u * 1024u};
  /// Maximum logical ticks accepted by one host wait request.
  std::uint64_t maxWaitTicks{1000000};
  /// Maximum retained bytes of one diagnostic message excerpt.
  std::size_t maxDiagnosticLength{256};
};

/// @brief Trusted policy grant of capability tokens to a script content identity.
///
/// A grant is host policy input, not authored content. Effective authority for a context
/// is the intersection of the script definition's declared requested tokens and the
/// matching grant's tokens. Multiple grants for one script identity are combined.
struct CapabilityGrant final
{
  /// Script definition identity receiving the grant.
  Content::ContentID script{};
  /// Granted capability tokens; unknown or malformed tokens are rejected at creation.
  std::vector<std::string> capabilities{};
};

/// @brief Borrowed host-state callbacks used by capability-scoped operations.
///
/// All callbacks must be non-null at runtime creation and must remain valid for the
/// runtime lifetime. Calls occur only on the engine thread inside event execution ticks.
/// Callbacks validate model targets and return errors through `Core::Status`; capability
/// checks, argument validation and accounting happen in the runtime before a callback.
struct HostCallbacks final
{
  /// Opaque host pointer passed to every callback.
  void* context{nullptr};
  /// Reads one host campaign counter.
  Core::Status (*readCounter)(void*, const Content::ContentID&, std::int64_t&){nullptr};
  /// Reads one host campaign flag.
  Core::Status (*readFlag)(void*, const Content::ContentID&, bool&){nullptr};
  /// Writes one host campaign counter value after range validation by the host.
  Core::Status (*writeCounter)(void*, const Content::ContentID&, std::int64_t){nullptr};
  /// Writes one host campaign flag value.
  Core::Status (*writeFlag)(void*, const Content::ContentID&, bool){nullptr};
  /// Reads the live actor subject's synthetic payload when present; sets `HasPayload`.
  Core::Status (*actorInfo)(void*, Sim::EntityID, Sim::EntityPayload&, bool&){nullptr};
  /// Reads the active field place local name.
  Core::Status (*fieldPlace)(void*, std::string&){nullptr};
  /// Reads the active leader coordinates and movement step count.
  Core::Status (*fieldLeader)(void*, std::int32_t&, std::int32_t&, std::uint64_t&){nullptr};
  /// Reads whether an active field object is solid.
  Core::Status (*fieldObjectSolid)(void*, std::string_view, bool&){nullptr};
  /// Reads whether a field object is active in the current scene.
  Core::Status (*fieldObjectPresent)(void*, std::string_view, bool&){nullptr};
  /// Reads whether a field actor is active in the current scene.
  Core::Status (*fieldActorPresent)(void*, std::string_view, bool&){nullptr};
  /// Changes whether an active field object is solid.
  Core::Status (*fieldSetObjectSolid)(void*, std::string_view, bool){nullptr};
  /// Records a bounded presentation-only signal token; must not mutate simulation state.
  Core::Status (*presentationEmit)(void*, std::string_view){nullptr};
};

/// @brief Monotonic host-owned execution context identifier.
using ContextID = std::uint64_t;

/// @brief Lifecycle state of one host-owned event execution context.
enum class ContextState : std::uint8_t
{
  /// Context is queued for its first execution.
  Queued,
  /// Context is currently executing on the engine thread.
  Running,
  /// Context is suspended on a host-owned logical-tick wait.
  Waiting,
  /// Context completed successfully.
  Completed,
  /// Context failed and was isolated; it never resumes.
  Failed,
  /// Context was explicitly cancelled by the host; it never resumes.
  Cancelled,
  /// Context was invalidated by actor destruction or session termination.
  Invalidated,
};

/// @brief Returns the stable lowercase context state name.
/// @param state State to name.
/// @return Static string such as `"waiting"`.
[[nodiscard]] const char* ToString(ContextState state) noexcept;

/// @brief Snapshot-style diagnostic view of one host-owned execution context.
///
/// Values are copies; actor handles are host inspection data and never grant authority.
/// Diagnostic strings are bounded excerpts. Terminal contexts retain no VM thread.
struct EventContextInfo final
{
  /// Monotonic context identity.
  ContextID id{0};
  /// Current lifecycle state.
  ContextState state{ContextState::Queued};
  /// Event definition identity.
  Content::ContentID eventID{};
  /// Script definition identity.
  Content::ContentID scriptID{};
  /// Trigger token that created this context.
  std::string trigger{};
  /// Normalized source path of the executed script.
  std::string sourcePath{};
  /// Entry function path of the executed script.
  std::string entry{};
  /// Whether the context has an actor subject.
  bool hasActor{false};
  /// Actor handle when `hasActor` is true; may have become stale after failure.
  Sim::EntityID actor{};
  /// Logical tick at which the invocation was created.
  std::uint64_t createdTick{0};
  /// Logical tick deadline for a wait; zero when not waiting.
  std::uint64_t waitDeadline{0};
  /// Nested invocation depth; top-level events have depth zero.
  std::uint32_t nestingDepth{0};
  /// Effective capability bitmask computed from declaration intersection with policy.
  CapabilityMask capabilities{0};
  /// Number of host-controlled resumes performed.
  std::uint64_t resumes{0};
  /// Cumulative Luau interrupt safepoints counted for this context.
  std::uint64_t safepointsTotal{0};
  /// Number of capability-authorized host operation invocations attempted for this
  /// context; includes calls later rejected for argument or host-state errors.
  std::uint64_t hostCalls{0};
  /// Bounded diagnostic failure code; empty unless failed, cancelled or invalidated.
  std::string diagnosticCode{};
  /// Bounded diagnostic message excerpt.
  std::string diagnosticMessage{};
  /// Source line associated with a failure; zero when unavailable.
  std::uint32_t diagnosticLine{0};
};

/// @brief Captured terminal execution context metadata; never contains VM threads or
/// coroutine stacks.
///
/// Only contexts in terminal states (`completed`, `failed`, `cancelled`, `invalidated`)
/// may be captured. `actorRecordIndex` is a canonical ordinal in the owning simulation's
/// live entity order used solely to reconstruct terminal diagnostic actor association
/// after entity restore; it is not a runtime handle or durable entity identity.
struct EventContextSnapshot final
{
  /// Monotonic context identity.
  ContextID id{0};
  /// Terminal lifecycle state.
  ContextState state{ContextState::Completed};
  /// Event definition identity.
  Content::ContentID eventID{};
  /// Script definition identity.
  Content::ContentID scriptID{};
  /// Trigger token that created this context.
  std::string trigger{};
  /// Whether the context had an actor subject.
  bool hasActor{false};
  /// Canonical live-entity ordinal for the actor subject when still alive at capture.
  std::optional<std::uint64_t> actorRecordIndex{};
  /// Logical tick at which the invocation was created.
  std::uint64_t createdTick{0};
  /// Logical tick deadline for a wait; zero when not waiting.
  std::uint64_t waitDeadline{0};
  /// Nested invocation depth; top-level events have depth zero.
  std::uint32_t nestingDepth{0};
  /// Effective capability bitmask.
  CapabilityMask capabilities{0};
  /// Number of host-controlled resumes performed.
  std::uint64_t resumes{0};
  /// Cumulative Luau interrupt safepoints counted for this context.
  std::uint64_t safepointsTotal{0};
  /// Number of capability-authorized host operation invocations attempted.
  std::uint64_t hostCalls{0};
  /// Bounded diagnostic failure code.
  std::string diagnosticCode{};
  /// Bounded diagnostic message excerpt.
  std::string diagnosticMessage{};
  /// Source line associated with a failure; zero when unavailable.
  std::uint32_t diagnosticLine{0};
  /// Semantic host-operation ledger hash.
  std::uint64_t ledgerHash{0xCBF29CE484222325ULL};

  friend bool operator==(const EventContextSnapshot&, const EventContextSnapshot&) = default;
};

/// @brief Captured terminal execution history for one event runtime.
struct EventRuntimeSnapshot final
{
  /// Next monotonic context identity assigned by the runtime.
  ContextID nextContextID{1};
  /// Terminal contexts in ascending identity order.
  std::vector<EventContextSnapshot> contexts{};

  friend bool operator==(const EventRuntimeSnapshot&, const EventRuntimeSnapshot&) = default;
};

/// @brief Owns one session's Luau VM, compiled script artifacts, host-managed event
/// contexts, deterministic scheduling, continuations, capabilities and budgets.
///
/// One instance owns at most one Luau VM and creates it only when created through
/// `Create`; no VM is created per tick. Compiled artifacts are produced once from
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
  /// simulation callback registered by `Create`.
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
  /// @return Status::Ok(); validation/`script.invalid_content`, `script.missing_source`,
  /// `script.unknown_capability`, `script.unsupported_host_api`,
  /// `script.diagnostic_limit`, `script.invalid_grant`, compile/load/entry codes;
  /// resource_exhausted/`script.source_limit_exceeded`, `script.compiled_limit_exceeded`,
  /// `script.memory_budget_exhausted`; simulation registration statuses.
  [[nodiscard]] static Core::Status Create(const Content::ResolvedContent& resolved, Sim::Simulation& simulation,
                                           const std::vector<Content::ScriptSource>& sources,
                                           const std::vector<CapabilityGrant>& grants, const ExecutionLimits& limits,
                                           const HostCallbacks& callbacks, std::unique_ptr<EventRuntime>& out);

  /// @brief Validates and queues one top-level event invocation without advancing time.
  /// @param trigger Event trigger token.
  /// @param actor Optional actor handle required by actor-scoped events and refused for
  /// campaign-scoped events.
  /// @param out Receives the new context identity only on success; unchanged on error.
  /// @return Status::Ok(); refused/`event.unknown_trigger`, `event.actor_required`,
  /// `event.actor_not_allowed`, `simulation.stopped`; validation/`event.invalid_actor`;
  /// resource_exhausted/`script.context_limit_exceeded`.
  [[nodiscard]] Core::Status Submit(std::string_view trigger, std::optional<Sim::EntityID> actor, ContextID& out);
  /// @brief Cancels a queued, waiting or running context by host request.
  /// @param id Context identity.
  /// @return Status::Ok(); validation/`event.invalid_context` for an unknown identity;
  /// refused/`event.context_terminal` for a terminal context.
  [[nodiscard]] Core::Status Cancel(ContextID id);
  /// @brief Invalidates all non-terminal contexts associated with a destroyed actor.
  /// @param actor Destroyed actor handle.
  /// @return Number of contexts invalidated.
  std::size_t InvalidateActor(Sim::EntityID actor);
  /// @brief Invalidates all non-terminal contexts with a bounded diagnostic code.
  /// @param code Diagnostic code such as `"session.terminated"`.
  /// @param message Bounded diagnostic message.
  /// @return Number of contexts invalidated.
  std::size_t InvalidateAll(std::string_view code, std::string_view message);
  /// @brief Returns copied inspection views of all retained contexts in identity order.
  [[nodiscard]] std::vector<EventContextInfo> Contexts() const;
  /// @brief Returns one context inspection view.
  /// @param id Context identity.
  /// @return Copy of the context view, or empty when the identity is not retained.
  [[nodiscard]] std::optional<EventContextInfo> Context(ContextID id) const;
  /// @brief Captures terminal execution context metadata for persistence.
  /// @param out Receives the snapshot only on success; unchanged on error.
  /// @return Status::Ok(); refused/`script.active_contexts` when any queued, running or
  /// waiting context exists (suspended continuations cannot be faithfully persisted).
  [[nodiscard]] Core::Status CaptureSnapshot(EventRuntimeSnapshot& out) const;
  /// @brief Validates a terminal execution snapshot against active content and bounds.
  /// @param snapshot Snapshot to validate.
  /// @param entityRecordCount Number of entity records in the restored simulation
  /// snapshot; actor ordinals must be within this count.
  /// @return Status::Ok(); validation/`event.invalid_snapshot` for non-terminal states,
  /// duplicate/out-of-order identities, invalid actor ordinals, missing script/event
  /// definitions, diagnostics exceeding configured bounds or invalid next identity;
  /// resource_exhausted/`event.context_limit_exceeded` when context count exceeds limit.
  [[nodiscard]] Core::Status ValidateSnapshot(const EventRuntimeSnapshot& snapshot,
                                              std::size_t entityRecordCount) const;
  /// @brief Restores validated terminal context metadata without VM threads.
  /// @param snapshot Previously validated snapshot.
  /// @param entityRecordCount Must match the restored live entity count.
  /// @return Status::Ok(); validation/`event.invalid_snapshot` or the validation status.
  [[nodiscard]] Core::Status RestoreSnapshot(const EventRuntimeSnapshot& snapshot, std::size_t entityRecordCount);
  /// @brief Appends canonical semantic execution state text for session fingerprints.
  ///
  /// Covers context metadata, diagnostics, resource counters and per-context ledger
  /// hashes of authorized host operation arguments/results. Excludes trace data, pointers
  /// and raw actor entity tokens.
  /// @param out Text buffer appended in place.
  void AppendSemanticText(std::string& out) const;
  /// @brief Returns the configured limits.
  [[nodiscard]] const ExecutionLimits& Limits() const noexcept;
  /// @brief Returns the number of compiled active script artifacts retained in memory.
  [[nodiscard]] std::size_t CompiledScriptCount() const noexcept;
  /// @brief Returns current allocated bytes in the VM allocation domain.
  [[nodiscard]] std::size_t VMMemoryBytes() const noexcept;
  /// @brief Returns peak allocated bytes observed in the VM allocation domain.
  [[nodiscard]] std::size_t VMPeakMemoryBytes() const noexcept;

private:
  struct Impl;
  explicit EventRuntime(std::unique_ptr<Impl> impl) noexcept;
  std::unique_ptr<Impl> impl_;
};

} // namespace CT::Scripting
