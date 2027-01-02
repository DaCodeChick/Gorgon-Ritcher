#pragma once

#include <ct/battle/battle_session.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/field/field_world.hpp>
#include <ct/presentation/presentation.hpp>
#include <ct/scripting/event_runtime.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>
#include <ct/sim/trace.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Campaign bootstrap, lifecycle, typed progression and independent session state.
namespace CT::Campaign
{

/// @brief Explicit lifecycle state of one campaign session.
enum class CampaignLifecycle : std::uint8_t
{
  /// Session accepts inputs and advances one logical tick per accepted input.
  Active,
  /// Session is suspended and refuses inputs until resumed.
  Paused,
  /// A terminal outcome was reached; the session refuses further progression.
  Completed,
  /// Session was explicitly terminated; it refuses further progression or restore.
  Terminated,
};

/// @brief Returns the canonical lowercase lifecycle name.
/// @param lifecycle Lifecycle state to name.
/// @return Stable static string such as `"active"`.
[[nodiscard]] const char* ToString(CampaignLifecycle lifecycle) noexcept;

/// @brief Trace configuration applied to a new campaign session.
struct CampaignOptions final
{
  /// Enables bounded diagnostic trace retention in the owned simulation.
  bool enableTrace{false};
  /// Maximum retained trace events when tracing is enabled; `0` means unlimited.
  std::size_t maxTraceEvents{1024};
  /// Validated Luau source files carried from content ingestion for active scripts.
  std::vector<Content::ScriptSource> scriptSources{};
  /// Trusted host capability grants keyed by script definition identity.
  std::vector<Scripting::CapabilityGrant> scriptGrants{};
  /// Resource and execution limits for the owned event runtime.
  Scripting::ExecutionLimits executionLimits{};
  /// Replaceable logical presentation provider; required when bootstrap binds a show.
  /// The provider must remain alive for the campaign session lifetime.
  Presentation::PresentationProvider* presentationProvider{nullptr};
  /// Requested presentation locale token; empty selects the show default locale.
  std::string presentationLocale{};
  /// Bounded logical presentation evaluation limits.
  Presentation::PresentationLimits presentationLimits{};
};

/// @brief One campaign counter state value in canonical identity order.
struct CampaignStateCounter final
{
  /// Counter definition identity.
  Content::ContentID id{};
  /// Current signed value within the declaration range.
  std::int64_t value{0};

  friend bool operator==(const CampaignStateCounter&, const CampaignStateCounter&) = default;
};

/// @brief One campaign flag state value in canonical identity order.
struct CampaignStateFlag final
{
  /// Flag definition identity.
  Content::ContentID id{};
  /// Current flag value.
  bool value{false};

  friend bool operator==(const CampaignStateFlag&, const CampaignStateFlag&) = default;
};

/// @brief In-memory snapshot of complete campaign session semantic state.
///
/// Contains campaign semantic state plus the owned simulation snapshot (content revision,
/// ticks, pause flag, entities, RNG streams, synthetic state and trace sequence). It is an
/// in-memory smoke-check value only and is not a serialized save, save slot or migration
/// format. Trace events themselves are not captured; restore clears the simulation trace.
struct CampaignSessionSnapshot final
{
  /// Campaign definition identity that produced the session.
  Content::ContentID campaignID{};
  /// Semantic revision of the resolved content bound to the session.
  std::string contentRevision{};
  /// Campaign lifecycle at snapshot time; only `active` and `paused` snapshots restore.
  CampaignLifecycle lifecycle{CampaignLifecycle::Active};
  /// Current campaign stage identity.
  Content::ContentID currentStage{};
  /// Reached terminal outcome identity, if any.
  std::optional<Content::ContentID> outcome{};
  /// Current campaign counters in canonical identity order.
  std::vector<CampaignStateCounter> counters{};
  /// Current campaign flags in canonical identity order.
  std::vector<CampaignStateFlag> flags{};
  /// Number of accepted transitions applied by the session.
  std::uint64_t transitionCount{0};
  /// Owned deterministic simulation snapshot.
  Sim::SimulationSnapshot simulation{};
  /// Optional semantic field world state when the session has an authored field world.
  std::optional<Field::FieldSnapshot> field{};

  friend bool operator==(const CampaignSessionSnapshot&, const CampaignSessionSnapshot&) = default;
};

/// @brief Durable semantic campaign state for M9 persistence capture and restoration.
///
/// This is a transfer value owned by domain capture/restore contracts, not a second
/// runtime state model. It contains the complete semantic campaign state plus references
/// to authoritative owned simulation, field, battle, terminal event-history and
/// presentation reconstruction state. It excludes traces, presentation provider frames,
/// runtime handles, backend resources and active execution continuations.
struct CampaignPersistentState final
{
  /// Campaign definition identity.
  Content::ContentID campaignID{};
  /// Semantic revision of the resolved content bound to the session.
  std::string contentRevision{};
  /// Campaign lifecycle; active, paused and completed states are persistable.
  CampaignLifecycle lifecycle{CampaignLifecycle::Active};
  /// Current campaign stage identity.
  Content::ContentID currentStage{};
  /// Reached terminal outcome identity, if any.
  std::optional<Content::ContentID> outcome{};
  /// Outcome success flag when an outcome was reached.
  std::optional<bool> outcomeSuccess{};
  /// Campaign counters in canonical identity order.
  std::vector<CampaignStateCounter> counters{};
  /// Campaign flags in canonical identity order.
  std::vector<CampaignStateFlag> flags{};
  /// Number of accepted campaign transitions.
  std::uint64_t transitionCount{0};
  /// Explicit deterministic seed recorded for the session.
  std::uint64_t seed{0};
  /// Owned deterministic simulation snapshot including clock, entities and RNG streams.
  Sim::SimulationSnapshot simulation{};
  /// Optional field world state when the campaign owns an authored field world.
  std::optional<Field::FieldSnapshot> field{};
  /// Authored field world identity when `field` is present.
  std::optional<Content::ContentID> fieldWorld{};
  /// Persistent battle-facing roster, progression, ledger and totals state.
  Battle::BattleCampaignState battle{};
  /// Terminal event execution history.
  Scripting::EventRuntimeSnapshot eventRuntime{};
  /// True when the session owns an event runtime (even if its history is empty).
  bool hasEventRuntime{false};
  /// Presentation show identity when the campaign owns a presentation session.
  std::optional<Content::ContentID> presentationShow{};
  /// Effective presentation locale setting.
  std::string presentationLocale{};
  /// Durable logical UI focus setting.
  std::string presentationFocus{};
  /// Most recent accepted field interaction descriptor used for logical presentation.
  Field::FieldInteractionOutcome lastFieldInteraction{};

  friend bool operator==(const CampaignPersistentState&, const CampaignPersistentState&) = default;
};

/// @brief Independent deterministic campaign session with explicit lifecycle and typed
/// input-driven progression.
///
/// A session is created from immutable resolved content, one active campaign definition
/// identity and an explicit seed. Construction validates the campaign definition,
/// bootstrap state, campaign state definitions, stage transitions, referenced identities
/// and initial values completely before publishing a session. Each session owns its own
/// `CT::Sim::Simulation`, entity store, named RNG stream (`campaign`) and campaign state;
/// immutable resolved content is shared without shared mutable state. No mutable global
/// registry exists.
///
/// Each accepted input executes exactly one logical simulation tick through a registered
/// simulation system. Preconditions, input token syntax, transition lookup, condition
/// evaluation and all effect results are validated before any campaign-state mutation:
/// refusals for paused/completed/terminated sessions, invalid input, unknown input,
/// unmet conditions or out-of-range effects leave campaign state and the simulation clock
/// unchanged. Once a tick begins, a failure returned by the simulation retains any
/// semantic mutations already applied according to the simulation failure contract;
/// callers requiring recovery must take an explicit snapshot beforehand. Allocation
/// failure follows fail-stop semantics rather than universal rollback.
///
/// Conditions are evaluated in stored order and form a conjunction. Effects are applied
/// in stored order against a validated copy of state and committed only when the tick
/// commits. Entering a terminal outcome completes the session after the tick succeeds.
/// Completed and terminated sessions refuse progression, pause, resume, terminate and
/// restore; a fresh session is created instead of restarting an existing one. The class
/// is single-threaded and non-copyable and non-movable.
class CampaignSession final
{
public:
  CampaignSession(const CampaignSession&) = delete;
  CampaignSession& operator=(const CampaignSession&) = delete;
  CampaignSession(CampaignSession&&) = delete;
  CampaignSession& operator=(CampaignSession&&) = delete;
  /// @brief Destroys the session and its owned simulation.
  ~CampaignSession();

  /// @brief Validates bootstrap inputs and publishes a fully initialized session.
  ///
  /// Validates the resolved content pointer and revision, campaign definition identity
  /// and family, resolved profile name, bootstrap definition, initial stage, initial
  /// counter/flag values, active counter/flag/stage/outcome definitions and all typed
  /// transition references before constructing the owned simulation. On any failure no
  /// session is published and `out` is unchanged.
  ///
  /// @param resolvedContent Immutable resolved content; retained by shared ownership.
  /// Must not be null and must have a non-empty semantic revision.
  /// @param campaignID Identity of an active `campaign.definition` in
  /// `resolvedContent`.
  /// @param seed Explicit deterministic seed for the session's `campaign` RNG stream.
  /// @param out Receives the new session only on success; unchanged on error.
  /// @param options Trace configuration for the owned simulation.
  /// @return Status::Ok(); validation/`content.missing`, `content.empty_revision`,
  /// `content.invalid_identity`, `content.missing_campaign`,
  /// `content.campaign_profile_mismatch` or `content.invalid_campaign_definition` for
  /// invalid bootstrap inputs, content or initial state.
  [[nodiscard]] static Core::Status Create(std::shared_ptr<const Content::ResolvedContent> resolvedContent,
                                           const Content::ContentID& campaignID, std::uint64_t seed,
                                           std::unique_ptr<CampaignSession>& out, CampaignOptions options = {});

  /// @brief Returns the current lifecycle state.
  [[nodiscard]] CampaignLifecycle Lifecycle() const noexcept;
  /// @brief Returns the campaign definition identity.
  [[nodiscard]] const Content::ContentID& CampaignID() const noexcept;
  /// @brief Returns immutable resolved content owned by this session.
  [[nodiscard]] const Content::ResolvedContent* ResolvedContent() const noexcept;
  /// @brief Returns the resolved content semantic revision.
  [[nodiscard]] const std::string& ContentRevision() const noexcept;
  /// @brief Returns the explicit seed used for the `campaign` RNG stream.
  [[nodiscard]] std::uint64_t Seed() const noexcept;
  /// @brief Returns the current stage identity.
  [[nodiscard]] const Content::ContentID& CurrentStage() const noexcept;
  /// @brief Returns the reached terminal outcome identity, if any.
  [[nodiscard]] const std::optional<Content::ContentID>& Outcome() const noexcept;
  /// @brief Returns whether a reached outcome is successful; empty when no outcome was
  /// reached.
  [[nodiscard]] std::optional<bool> OutcomeSuccess() const noexcept;
  /// @brief Returns the number of accepted transitions applied by this session.
  [[nodiscard]] std::uint64_t TransitionCount() const noexcept;

  /// @brief Reads one campaign counter by definition identity.
  /// @param id Counter identity.
  /// @param out Receives the value only on success; unchanged on error.
  /// @return Status::Ok(); validation/`campaign.unknown_counter` when no active counter
  /// with this identity exists.
  [[nodiscard]] Core::Status Counter(const Content::ContentID& id, std::int64_t& out) const;
  /// @brief Reads one campaign flag by definition identity.
  /// @param id Flag identity.
  /// @param out Receives the value only on success; unchanged on error.
  /// @return Status::Ok(); validation/`campaign.unknown_flag` when no active flag with
  /// this identity exists.
  [[nodiscard]] Core::Status Flag(const Content::ContentID& id, bool& out) const;
  /// @brief Returns all campaign counters in canonical identity order.
  [[nodiscard]] const std::vector<CampaignStateCounter>& Counters() const noexcept;
  /// @brief Returns all campaign flags in canonical identity order.
  [[nodiscard]] const std::vector<CampaignStateFlag>& Flags() const noexcept;

  /// @brief Creates one actor entity with a synthetic payload in the session's entity store.
  /// @param tag Synthetic actor payload tag.
  /// @param value Synthetic actor payload value.
  /// @param out Receives the new live handle only on success; unchanged on error.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the owning
  /// entity-store status.
  [[nodiscard]] Core::Status CreateActor(std::uint64_t tag, std::int64_t value, Sim::EntityID& out);
  /// @brief Destroys a live actor and invalidates non-terminal contexts bound to it.
  /// @param actor Live handle owned by this session.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the entity-store
  /// handle status. Contexts are invalidated only after the entity is destroyed.
  [[nodiscard]] Core::Status DestroyActor(Sim::EntityID actor);

  /// @brief Queues one event invocation for deterministic execution on a later tick.
  /// @param trigger Event trigger token resolved from active content.
  /// @param actor Optional live actor handle required by actor-scoped events and
  /// refused for campaign-scoped events.
  /// @param out Optional receiver for the created context identity on success.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; refused/
  /// `campaign.event_runtime_unavailable` when active content declares no events;
  /// otherwise the event runtime submission status.
  [[nodiscard]] Core::Status SubmitEvent(std::string_view trigger, std::optional<Sim::EntityID> actor,
                                         Scripting::ContextID* out = nullptr);
  /// @brief Returns the owned field runtime, or null when this campaign has no field world.
  [[nodiscard]] const Field::FieldRuntime* FieldRuntime() const noexcept;

  /// @brief Stages one leader movement request for execution in the next tick.
  /// @param direction Cardinal movement direction.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when not active; refused/`campaign.field_runtime_unavailable`
  /// when no field world is active; otherwise the field runtime status
  /// (`field.uninitialized`, `field.command_pending`, `field.invalid_direction`).
  [[nodiscard]] Core::Status PrepareFieldMove(Content::FieldDirection direction);
  /// @brief Stages an explicit block-free handover request for the next tick.
  /// @param destination Destination place local identity.
  /// @param x Destination x coordinate.
  /// @param y Destination y coordinate.
  /// @return Status::Ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_place`, `field.handover_same_place`, `field.command_pending`).
  [[nodiscard]] Core::Status PrepareFieldHandover(const Field::FieldPlaceID& destination, std::int32_t x,
                                                  std::int32_t y);
  /// @brief Stages a persistent or scene-local non-leader actor leave-play request.
  /// @param actor Active actor local identity.
  /// @return Status::Ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_actor`, `field.actor_not_present`, `field.leader_cannot_leave`).
  [[nodiscard]] Core::Status PrepareFieldLeaveActor(const Field::FieldActorID& actor);
  /// @brief Stages an object leave-play request for the next tick.
  /// @param object Active object local identity.
  /// @return Status::Ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_object`, `field.object_not_present`).
  [[nodiscard]] Core::Status PrepareFieldLeaveObject(const Field::FieldObjectID& object);

  /// @brief Submits an active actor's interaction event and advances one field turn.
  /// @param actor Active actor local identity.
  /// @return Status::Ok(); campaign lifecycle, missing event runtime or field command
  /// refusals; field runtime status (`field.unknown_actor`, `field.actor_not_present`,
  /// `field.no_interaction`); event runtime submission status; simulation tick status.
  [[nodiscard]] Core::Status FieldInteractActor(const Field::FieldActorID& actor);
  /// @brief Submits an active object's interaction event and advances one field turn.
  /// @param object Active object local identity.
  /// @return Status::Ok(); campaign lifecycle, missing event runtime or field command
  /// refusals; field runtime status (`field.unknown_object`, `field.object_not_present`,
  /// `field.no_interaction`); event runtime submission status; simulation tick status.
  [[nodiscard]] Core::Status FieldInteractObject(const Field::FieldObjectID& object);
  /// @brief Returns the most recent accepted field interaction outcome.
  [[nodiscard]] const Field::FieldInteractionOutcome& LastFieldInteractionOutcome() const noexcept;

  /// @brief Advances one logical simulation tick without a campaign input transition.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the simulation
  /// advance status. Event contexts submitted before the tick execute in the simulate
  /// phase after declarative campaign progression and field system execution.
  [[nodiscard]] Core::Status Advance();
  /// @brief Returns copied inspection views of all event contexts in identity order.
  [[nodiscard]] std::vector<Scripting::EventContextInfo> EventContexts() const;
  /// @brief Returns one event context inspection view, or empty when unavailable.
  [[nodiscard]] std::optional<Scripting::EventContextInfo> EventContext(Scripting::ContextID id) const;
  /// @brief Cancels a queued or waiting event context by host request.
  /// @param id Context identity.
  /// @return Status::Ok(); refused/`campaign.terminated` or `campaign.completed` when
  /// the session is terminal; refused/`campaign.event_runtime_unavailable` when no
  /// runtime exists; otherwise the event runtime cancellation status.
  [[nodiscard]] Core::Status CancelEvent(Scripting::ContextID id);
  /// @brief Returns the owned event runtime for read-only inspection, or null when
  /// active content declares no events.
  [[nodiscard]] const Scripting::EventRuntime* EventRuntime() const noexcept;
  /// @brief Returns the owned presentation session for read-only inspection, or null
  /// when the active bootstrap does not bind a presentation show.
  [[nodiscard]] const Presentation::PresentationSession* PresentationSession() const noexcept;
  /// @brief Returns the most recent logical presentation frame, if a show is active.
  [[nodiscard]] const std::optional<Presentation::PresentationFrame>& LastPresentationFrame() const noexcept;

  /// @brief Pauses an active session and its owned simulation.
  /// @return Status::Ok(); refused/`campaign.already_paused` when already paused,
  /// refused/`campaign.completed` when completed, refused/`campaign.terminated` when
  /// terminated, or the simulation pause status.
  [[nodiscard]] Core::Status Pause();
  /// @brief Resumes a paused session and its owned simulation.
  /// @return Status::Ok(); refused/`campaign.not_paused` when not paused,
  /// refused/`campaign.completed` when completed, refused/`campaign.terminated` when
  /// terminated, or the simulation resume status.
  [[nodiscard]] Core::Status Resume();
  /// @brief Terminates an active or paused session and stops its owned simulation.
  /// @return Status::Ok(); refused/`campaign.completed` when completed,
  /// refused/`campaign.terminated` when already terminated, or the simulation shutdown
  /// status.
  [[nodiscard]] Core::Status Terminate();

  /// @brief Accepts one typed input command and executes one logical simulation tick.
  ///
  /// Pre-mutation validation order: lifecycle is active; input is a bounded lowercase
  /// token; current stage exists and has a transition for the input; every condition
  /// holds in stored order; every effect is applicable to a copy of state with counter
  /// bounds and overflow checks; transition target is an active stage or outcome. Only
  /// then is a pending transition staged and `Simulation::AdvanceTick()` invoked. The
  /// registered progression system creates one deterministic entity, commits the
  /// validated next state, increments the transition count and records optional trace
  /// events. If the tick succeeds and the target is an outcome, lifecycle becomes
  /// `completed`; otherwise it stays `active`.
  ///
  /// @param input Command token; caller-owned and copied only when tracing or pending
  /// transition staging requires it.
  /// @return Status::Ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated`, `campaign.unknown_input` or `campaign.condition_unmet`;
  /// validation/`content.invalid_campaign_definition` for malformed input,
  /// `campaign.counter_out_of_range` for a failed effect bound/overflow check,
  /// `campaign.invalid_state` for inconsistent resolved content, or a simulation tick
  /// status. Every returned refusal before tick execution leaves campaign state, clock
  /// and entities unchanged.
  [[nodiscard]] Core::Status SubmitInput(std::string_view input);

  /// @brief Begins an explicit campaign/field-to-battle handover.
  ///
  /// While a handover is active the campaign refuses input, field commands, ticks and
  /// snapshots. Field entities, actor handles, pending scene commands and pending
  /// interaction observations are retained untouched and suspended for explicit resume.
  /// @param provider Battle provider profile identity.
  /// @param encounter Encounter local identity inside that profile.
  /// @param seed Deterministic battle seed recorded in the handover description.
  /// @param out Receives the handover description only on success.
  /// @return Status::Ok(); refused/`campaign.battle_active` when a handover is active,
  /// `campaign.paused`/`campaign.completed`/`campaign.terminated` when not active,
  /// `campaign.field_runtime_unavailable` without a field world,
  /// `campaign.battle_provider_missing` for an unknown provider or
  /// `campaign.battle_encounter_missing` for an undeclared encounter.
  [[nodiscard]] Core::Status BeginBattleHandover(const Content::ContentID& provider,
                                                 const Content::ContentID& encounter, std::uint64_t seed,
                                                 Battle::FieldBattleHandover& out);

  /// @brief Applies a completed battle outcome and clears an active handover.
  /// @param outcome Completed battle outcome.
  /// @return Status::Ok(); battle outcome validation statuses; refused/
  /// `campaign.battle_outcome_applied` for duplicate battle token; campaign lifecycle
  /// refusals; `campaign.no_battle_handover` without an active handover. No campaign
  /// state changes when validation fails.
  [[nodiscard]] Core::Status FinishBattleHandover(const Battle::BattleOutcome& outcome);

  /// @brief Cancels an active handover without applying any battle outcome.
  /// @return Status::Ok(); refused/`campaign.no_battle_handover` when none is active.
  [[nodiscard]] Core::Status CancelBattleHandover();

  /// @brief Applies a battle outcome directly without requiring an active handover.
  /// @param outcome Completed battle outcome.
  /// @return Status::Ok(); refused/`campaign.battle_outcome_applied` for duplicate token,
  /// campaign lifecycle refusals; validation for unknown or out-of-bounds references.
  [[nodiscard]] Core::Status ApplyBattleOutcome(const Battle::BattleOutcome& outcome);

  /// @brief Reports whether an explicit battle handover is active.
  [[nodiscard]] bool BattleHandoverActive() const noexcept;
  /// @brief Returns the active handover description, or empty when none is active.
  [[nodiscard]] const std::optional<Battle::FieldBattleHandover>& BattleHandover() const noexcept;
  /// @brief Returns persistent battle-facing roster/counter/outcome state for inspection.
  [[nodiscard]] const Battle::BattleCampaignState& BattleCampaignState() const noexcept;
  /// @brief Evaluates one mapped battle semantic observation through the owned presentation session.
  /// @param observation Battle observation to map and evaluate.
  /// @param logicalTick Authoritative logical tick at observation time.
  /// @param sceneKey Logical presentation scene key.
  /// @param out Optional receiver for the evaluated presentation frame.
  /// @return Status::Ok(); refused/`campaign.presentation_unavailable`; presentation statuses.
  [[nodiscard]] Core::Status EvaluateBattlePresentation(const Battle::BattleObservation& observation,
                                                        std::uint64_t logicalTick, std::string sceneKey,
                                                        Presentation::PresentationFrame* out = nullptr);

  /// @brief Captures durable semantic campaign state for persistence.
  ///
  /// Refuses terminated campaigns, active battle handovers, pending field commands or
  /// observations, pending presentation signals and any non-terminal event context. The
  /// presence of event definitions, terminal event history or a presentation session is
  /// not by itself a refusal. Completed campaigns record their terminal outcome. The
  /// existing in-memory `Snapshot()` contract is unchanged.
  /// @param out Receives persistent state only on success; unchanged on error.
  /// @return Status::Ok(); refused/`campaign.terminated`, `campaign.battle_active`,
  /// `campaign.execution_state_unsupported` for active execution state, or the owning
  /// simulation/field/runtime capture status.
  [[nodiscard]] Core::Status CapturePersistentState(CampaignPersistentState& out) const;
  /// @brief Validates persistent state against this session's content and runtime
  /// bindings without mutating the session.
  /// @param state State to validate.
  /// @return Status::Ok(); validation/`campaign.invalid_persistent_state`, owning
  /// simulation/field/event/presentation validation statuses or missing-content codes.
  [[nodiscard]] Core::Status ValidatePersistentState(const CampaignPersistentState& state) const;
  /// @brief Validates and restores durable semantic state into this fresh session.
  ///
  /// All structural and domain validation occurs before mutation. On success the
  /// simulation, field, event terminal history, battle state, campaign progression and
  /// reconstructed presentation session are replaced; earlier entity handles become
  /// stale through simulation restore. Initialization side effects do not overwrite
  /// restored state.
  /// @param state Validated persistent state captured from equivalent resolved content.
  /// @return Status::Ok(); refused/`campaign.invalid_state` when the session cannot
  /// restore; validation statuses from persistent-state validation, simulation restore,
  /// field restore, event restore or presentation reconstruction.
  [[nodiscard]] Core::Status RestorePersistentState(const CampaignPersistentState& state);

  /// @brief Captures complete in-memory campaign and simulation state.
  /// @param out Receives the snapshot only on success; unchanged on error.
  /// @return Status::Ok(); refused/`campaign.terminated` for a terminated session,
  /// refused/`campaign.execution_state_unsupported` when an event runtime exists because
  /// suspended execution and continuation state cannot be omitted, or the simulation
  /// snapshot status. Allowed while active, paused or completed without an event runtime.
  [[nodiscard]] Core::Status Snapshot(CampaignSessionSnapshot& out) const;
  /// @brief Validates and restores an in-memory snapshot taken before completion.
  ///
  /// Validates campaign identity, content revision, snapshot lifecycle, stage/outcome
  /// references, exact counter/flag sets, value ranges, transition/tick consistency and
  /// simulation state before any mutation. A successful restore replaces campaign state
  /// and simulation state; simulation restore advances the entity-store restoration
  /// epoch, invalidating earlier entity handles. On validation failure the session is
  /// unchanged. Allocation failure during simulation restore follows the simulation's
  /// fail-stop contract.
  ///
  /// @param snapshot Snapshot to restore.
  /// @return Status::Ok(); refused/`campaign.completed` or `campaign.terminated` for a
  /// completed or terminated session; refused/`campaign.execution_state_unsupported` when
  /// an event runtime exists; validation/`campaign.snapshot_mismatch` for a different
  /// campaign or content revision; validation/`campaign.invalid_snapshot` for an invalid
  /// snapshot lifecycle or campaign state; simulation restore statuses.
  [[nodiscard]] Core::Status Restore(const CampaignSessionSnapshot& snapshot);

  /// @brief Computes a canonical semantic fingerprint on demand.
  /// @return FNV-1a 64 fingerprint of canonical campaign state text covering campaign
  /// identity, resolved content revision, seed, lifecycle, current stage, outcome and
  /// success, transition count, counters, flags and the owned simulation semantic state
  /// fingerprint. Excludes trace data, filesystem paths, pointers and provenance.
  [[nodiscard]] std::uint64_t SemanticFingerprint() const;

  /// @brief Returns the owned simulation for read-only inspection.
  [[nodiscard]] const Sim::Simulation& Simulation() const noexcept;
  /// @brief Returns the owned entity store for read-only inspection.
  [[nodiscard]] const Sim::EntityStore& Entities() const noexcept;
  /// @brief Returns retained diagnostic trace events from the owned simulation.
  [[nodiscard]] const std::vector<Sim::TraceEvent>& Trace() const noexcept;
  /// @brief Formats the retained trace as canonical text.
  /// @return Deterministic trace text; empty when tracing is disabled or cleared.
  [[nodiscard]] std::string TraceText() const;
  /// @brief Returns the FNV-1a 64 fingerprint of the retained trace text.
  [[nodiscard]] std::uint64_t TraceFingerprint() const;

private:
  struct PendingTransition final
  {
    Content::ContentID target{};
    bool targetIsOutcome{false};
    bool outcomeSuccess{false};
    std::vector<CampaignStateCounter> nextCounters{};
    std::vector<CampaignStateFlag> nextFlags{};
    std::string traceInput{};
  };

  CampaignSession(std::shared_ptr<const Content::ResolvedContent> resolvedContent, Content::ContentID campaignID,
                  std::string contentRevision, std::uint64_t seed, Content::ContentID currentStage,
                  std::vector<CampaignStateCounter> counters, std::vector<CampaignStateFlag> flags);

  [[nodiscard]] Core::Status RunProgressionSystem(Sim::SimulationContext& context);
  [[nodiscard]] Core::Status WriteScriptCounter(const Content::ContentID& id, std::int64_t value);
  [[nodiscard]] Core::Status WriteScriptFlag(const Content::ContentID& id, bool value);
  static Core::Status ReadCounterCallback(void* context, const Content::ContentID& id, std::int64_t& out);
  static Core::Status ReadFlagCallback(void* context, const Content::ContentID& id, bool& out);
  static Core::Status WriteCounterCallback(void* context, const Content::ContentID& id, std::int64_t value);
  static Core::Status WriteFlagCallback(void* context, const Content::ContentID& id, bool value);
  static Core::Status ActorInfoCallback(void* context, Sim::EntityID actor, Sim::EntityPayload& payload,
                                        bool& hasPayload);
  static Core::Status FieldPlaceCallback(void* context, std::string& out);
  static Core::Status FieldLeaderCallback(void* context, std::int32_t& x, std::int32_t& y, std::uint64_t& steps);
  static Core::Status FieldObjectSolidCallback(void* context, std::string_view object, bool& out);
  static Core::Status FieldObjectPresentCallback(void* context, std::string_view object, bool& out);
  static Core::Status FieldActorPresentCallback(void* context, std::string_view actor, bool& out);
  static Core::Status FieldSetObjectSolidCallback(void* context, std::string_view object, bool solid);
  [[nodiscard]] Core::Status SubmitFieldInteraction(bool actorTarget, std::string_view name,
                                                    const Content::ContentID& eventID, Sim::EntityID target);
  [[nodiscard]] Core::Status FieldCommandRefusal() const;
  [[nodiscard]] Core::Status RefreshPresentation();
  [[nodiscard]] Core::Status BattleHandoverRefusal() const;
  static Core::Status PresentationEmitCallback(void* context, std::string_view key);

  std::shared_ptr<const Content::ResolvedContent> content_{};
  Content::ContentID campaignID_{};
  std::string contentRevision_{};
  std::uint64_t seed_{0};
  CampaignLifecycle lifecycle_{CampaignLifecycle::Active};
  Content::ContentID currentStage_{};
  std::optional<Content::ContentID> outcome_{};
  std::optional<bool> outcomeSuccess_{};
  std::vector<CampaignStateCounter> counters_{};
  std::vector<CampaignStateFlag> flags_{};
  std::uint64_t transitionCount_{0};
  Sim::Simulation simulation_{};
  std::unique_ptr<Field::FieldRuntime> fieldRuntime_{};
  std::unique_ptr<Scripting::EventRuntime> eventRuntime_{};
  std::unique_ptr<Presentation::PresentationSession> presentationSession_{};
  std::optional<Presentation::PresentationFrame> lastPresentationFrame_{};
  std::vector<std::string> pendingPresentationSignals_{};
  std::string presentationFocus_{};
  Presentation::PresentationLimits presentationLimits_{};
  Presentation::PresentationProvider* presentationProvider_{nullptr};
  Content::ContentID presentationShowID_{};
  std::string presentationLocale_{};
  std::optional<PendingTransition> pending_{};
  Field::FieldInteractionOutcome lastFieldInteraction_{};
  std::optional<Battle::FieldBattleHandover> activeHandover_{};
  Battle::BattleCampaignState battleState_{};
};

/// @brief Maps one battle semantic observation onto the logical presentation observation contract.
/// @param observation Battle observation; carries no runtime handles.
/// @param logicalTick Authoritative logical tick.
/// @param sceneKey Logical presentation scene key.
/// @return Caller-owned presentation observation with one semantic entity and bounded signals.
[[nodiscard]] Presentation::PresentationObservation
MapBattlePresentationObservation(const Battle::BattleObservation& observation, std::uint64_t logicalTick,
                                 std::string sceneKey);

} // namespace CT::Campaign
