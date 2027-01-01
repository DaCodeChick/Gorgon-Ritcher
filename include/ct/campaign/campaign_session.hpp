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
namespace ct::campaign
{

/// @brief Explicit lifecycle state of one campaign session.
enum class CampaignLifecycle : std::uint8_t
{
  /// Session accepts inputs and advances one logical tick per accepted input.
  active,
  /// Session is suspended and refuses inputs until resumed.
  paused,
  /// A terminal outcome was reached; the session refuses further progression.
  completed,
  /// Session was explicitly terminated; it refuses further progression or restore.
  terminated,
};

/// @brief Returns the canonical lowercase lifecycle name.
/// @param lifecycle Lifecycle state to name.
/// @return Stable static string such as `"active"`.
[[nodiscard]] const char* to_string(CampaignLifecycle lifecycle) noexcept;

/// @brief Trace configuration applied to a new campaign session.
struct CampaignOptions final
{
  /// Enables bounded diagnostic trace retention in the owned simulation.
  bool enable_trace{false};
  /// Maximum retained trace events when tracing is enabled; `0` means unlimited.
  std::size_t max_trace_events{1024};
  /// Validated Luau source files carried from content ingestion for active scripts.
  std::vector<content::ScriptSource> script_sources{};
  /// Trusted host capability grants keyed by script definition identity.
  std::vector<scripting::CapabilityGrant> script_grants{};
  /// Resource and execution limits for the owned event runtime.
  scripting::ExecutionLimits execution_limits{};
  /// Replaceable logical presentation provider; required when bootstrap binds a show.
  /// The provider must remain alive for the campaign session lifetime.
  presentation::PresentationProvider* presentation_provider{nullptr};
  /// Requested presentation locale token; empty selects the show default locale.
  std::string presentation_locale{};
  /// Bounded logical presentation evaluation limits.
  presentation::PresentationLimits presentation_limits{};
};

/// @brief One campaign counter state value in canonical identity order.
struct CampaignStateCounter final
{
  /// Counter definition identity.
  content::ContentId id{};
  /// Current signed value within the declaration range.
  std::int64_t value{0};

  friend bool operator==(const CampaignStateCounter&, const CampaignStateCounter&) = default;
};

/// @brief One campaign flag state value in canonical identity order.
struct CampaignStateFlag final
{
  /// Flag definition identity.
  content::ContentId id{};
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
  content::ContentId campaign_id{};
  /// Semantic revision of the resolved content bound to the session.
  std::string content_revision{};
  /// Campaign lifecycle at snapshot time; only `active` and `paused` snapshots restore.
  CampaignLifecycle lifecycle{CampaignLifecycle::active};
  /// Current campaign stage identity.
  content::ContentId current_stage{};
  /// Reached terminal outcome identity, if any.
  std::optional<content::ContentId> outcome{};
  /// Current campaign counters in canonical identity order.
  std::vector<CampaignStateCounter> counters{};
  /// Current campaign flags in canonical identity order.
  std::vector<CampaignStateFlag> flags{};
  /// Number of accepted transitions applied by the session.
  std::uint64_t transition_count{0};
  /// Owned deterministic simulation snapshot.
  sim::SimulationSnapshot simulation{};
  /// Optional semantic field world state when the session has an authored field world.
  std::optional<field::FieldSnapshot> field{};

  friend bool operator==(const CampaignSessionSnapshot&, const CampaignSessionSnapshot&) = default;
};

/// @brief Independent deterministic campaign session with explicit lifecycle and typed
/// input-driven progression.
///
/// A session is created from immutable resolved content, one active campaign definition
/// identity and an explicit seed. Construction validates the campaign definition,
/// bootstrap state, campaign state definitions, stage transitions, referenced identities
/// and initial values completely before publishing a session. Each session owns its own
/// `ct::sim::Simulation`, entity store, named RNG stream (`campaign`) and campaign state;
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
  /// @param resolved_content Immutable resolved content; retained by shared ownership.
  /// Must not be null and must have a non-empty semantic revision.
  /// @param campaign_id Identity of an active `campaign.definition` in
  /// `resolved_content`.
  /// @param seed Explicit deterministic seed for the session's `campaign` RNG stream.
  /// @param out Receives the new session only on success; unchanged on error.
  /// @param options Trace configuration for the owned simulation.
  /// @return Status::ok(); validation/`content.missing`, `content.empty_revision`,
  /// `content.invalid_identity`, `content.missing_campaign`,
  /// `content.campaign_profile_mismatch` or `content.invalid_campaign_definition` for
  /// invalid bootstrap inputs, content or initial state.
  [[nodiscard]] static core::Status create(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                           const content::ContentId& campaign_id, std::uint64_t seed,
                                           std::unique_ptr<CampaignSession>& out, CampaignOptions options = {});

  /// @brief Returns the current lifecycle state.
  [[nodiscard]] CampaignLifecycle lifecycle() const noexcept;
  /// @brief Returns the campaign definition identity.
  [[nodiscard]] const content::ContentId& campaign_id() const noexcept;
  /// @brief Returns immutable resolved content owned by this session.
  [[nodiscard]] const content::ResolvedContent* resolved_content() const noexcept;
  /// @brief Returns the resolved content semantic revision.
  [[nodiscard]] const std::string& content_revision() const noexcept;
  /// @brief Returns the explicit seed used for the `campaign` RNG stream.
  [[nodiscard]] std::uint64_t seed() const noexcept;
  /// @brief Returns the current stage identity.
  [[nodiscard]] const content::ContentId& current_stage() const noexcept;
  /// @brief Returns the reached terminal outcome identity, if any.
  [[nodiscard]] const std::optional<content::ContentId>& outcome() const noexcept;
  /// @brief Returns whether a reached outcome is successful; empty when no outcome was
  /// reached.
  [[nodiscard]] std::optional<bool> outcome_success() const noexcept;
  /// @brief Returns the number of accepted transitions applied by this session.
  [[nodiscard]] std::uint64_t transition_count() const noexcept;

  /// @brief Reads one campaign counter by definition identity.
  /// @param id Counter identity.
  /// @param out Receives the value only on success; unchanged on error.
  /// @return Status::ok(); validation/`campaign.unknown_counter` when no active counter
  /// with this identity exists.
  [[nodiscard]] core::Status counter(const content::ContentId& id, std::int64_t& out) const;
  /// @brief Reads one campaign flag by definition identity.
  /// @param id Flag identity.
  /// @param out Receives the value only on success; unchanged on error.
  /// @return Status::ok(); validation/`campaign.unknown_flag` when no active flag with
  /// this identity exists.
  [[nodiscard]] core::Status flag(const content::ContentId& id, bool& out) const;
  /// @brief Returns all campaign counters in canonical identity order.
  [[nodiscard]] const std::vector<CampaignStateCounter>& counters() const noexcept;
  /// @brief Returns all campaign flags in canonical identity order.
  [[nodiscard]] const std::vector<CampaignStateFlag>& flags() const noexcept;

  /// @brief Creates one actor entity with a synthetic payload in the session's entity store.
  /// @param tag Synthetic actor payload tag.
  /// @param value Synthetic actor payload value.
  /// @param out Receives the new live handle only on success; unchanged on error.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the owning
  /// entity-store status.
  [[nodiscard]] core::Status create_actor(std::uint64_t tag, std::int64_t value, sim::EntityId& out);
  /// @brief Destroys a live actor and invalidates non-terminal contexts bound to it.
  /// @param actor Live handle owned by this session.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the entity-store
  /// handle status. Contexts are invalidated only after the entity is destroyed.
  [[nodiscard]] core::Status destroy_actor(sim::EntityId actor);

  /// @brief Queues one event invocation for deterministic execution on a later tick.
  /// @param trigger Event trigger token resolved from active content.
  /// @param actor Optional live actor handle required by actor-scoped events and
  /// refused for campaign-scoped events.
  /// @param out Optional receiver for the created context identity on success.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; refused/
  /// `campaign.event_runtime_unavailable` when active content declares no events;
  /// otherwise the event runtime submission status.
  [[nodiscard]] core::Status submit_event(std::string_view trigger, std::optional<sim::EntityId> actor,
                                          scripting::ContextId* out = nullptr);
  /// @brief Returns the owned field runtime, or null when this campaign has no field world.
  [[nodiscard]] const field::FieldRuntime* field_runtime() const noexcept;

  /// @brief Stages one leader movement request for execution in the next tick.
  /// @param direction Cardinal movement direction.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when not active; refused/`campaign.field_runtime_unavailable`
  /// when no field world is active; otherwise the field runtime status
  /// (`field.uninitialized`, `field.command_pending`, `field.invalid_direction`).
  [[nodiscard]] core::Status prepare_field_move(content::FieldDirection direction);
  /// @brief Stages an explicit block-free handover request for the next tick.
  /// @param destination Destination place local identity.
  /// @param x Destination x coordinate.
  /// @param y Destination y coordinate.
  /// @return Status::ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_place`, `field.handover_same_place`, `field.command_pending`).
  [[nodiscard]] core::Status prepare_field_handover(const field::FieldPlaceId& destination, std::int32_t x,
                                                    std::int32_t y);
  /// @brief Stages a persistent or scene-local non-leader actor leave-play request.
  /// @param actor Active actor local identity.
  /// @return Status::ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_actor`, `field.actor_not_present`, `field.leader_cannot_leave`).
  [[nodiscard]] core::Status prepare_field_leave_actor(const field::FieldActorId& actor);
  /// @brief Stages an object leave-play request for the next tick.
  /// @param object Active object local identity.
  /// @return Status::ok(); campaign lifecycle refusals; field runtime status
  /// (`field.unknown_object`, `field.object_not_present`).
  [[nodiscard]] core::Status prepare_field_leave_object(const field::FieldObjectId& object);

  /// @brief Submits an active actor's interaction event and advances one field turn.
  /// @param actor Active actor local identity.
  /// @return Status::ok(); campaign lifecycle, missing event runtime or field command
  /// refusals; field runtime status (`field.unknown_actor`, `field.actor_not_present`,
  /// `field.no_interaction`); event runtime submission status; simulation tick status.
  [[nodiscard]] core::Status field_interact_actor(const field::FieldActorId& actor);
  /// @brief Submits an active object's interaction event and advances one field turn.
  /// @param object Active object local identity.
  /// @return Status::ok(); campaign lifecycle, missing event runtime or field command
  /// refusals; field runtime status (`field.unknown_object`, `field.object_not_present`,
  /// `field.no_interaction`); event runtime submission status; simulation tick status.
  [[nodiscard]] core::Status field_interact_object(const field::FieldObjectId& object);
  /// @brief Returns the most recent accepted field interaction outcome.
  [[nodiscard]] const field::FieldInteractionOutcome& last_field_interaction_outcome() const noexcept;

  /// @brief Advances one logical simulation tick without a campaign input transition.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated` when the session is not active; otherwise the simulation
  /// advance status. Event contexts submitted before the tick execute in the simulate
  /// phase after declarative campaign progression and field system execution.
  [[nodiscard]] core::Status advance();
  /// @brief Returns copied inspection views of all event contexts in identity order.
  [[nodiscard]] std::vector<scripting::EventContextInfo> event_contexts() const;
  /// @brief Returns one event context inspection view, or empty when unavailable.
  [[nodiscard]] std::optional<scripting::EventContextInfo> event_context(scripting::ContextId id) const;
  /// @brief Cancels a queued or waiting event context by host request.
  /// @param id Context identity.
  /// @return Status::ok(); refused/`campaign.terminated` or `campaign.completed` when
  /// the session is terminal; refused/`campaign.event_runtime_unavailable` when no
  /// runtime exists; otherwise the event runtime cancellation status.
  [[nodiscard]] core::Status cancel_event(scripting::ContextId id);
  /// @brief Returns the owned event runtime for read-only inspection, or null when
  /// active content declares no events.
  [[nodiscard]] const scripting::EventRuntime* event_runtime() const noexcept;
  /// @brief Returns the owned presentation session for read-only inspection, or null
  /// when the active bootstrap does not bind a presentation show.
  [[nodiscard]] const presentation::PresentationSession* presentation_session() const noexcept;
  /// @brief Returns the most recent logical presentation frame, if a show is active.
  [[nodiscard]] const std::optional<presentation::PresentationFrame>& last_presentation_frame() const noexcept;

  /// @brief Pauses an active session and its owned simulation.
  /// @return Status::ok(); refused/`campaign.already_paused` when already paused,
  /// refused/`campaign.completed` when completed, refused/`campaign.terminated` when
  /// terminated, or the simulation pause status.
  [[nodiscard]] core::Status pause();
  /// @brief Resumes a paused session and its owned simulation.
  /// @return Status::ok(); refused/`campaign.not_paused` when not paused,
  /// refused/`campaign.completed` when completed, refused/`campaign.terminated` when
  /// terminated, or the simulation resume status.
  [[nodiscard]] core::Status resume();
  /// @brief Terminates an active or paused session and stops its owned simulation.
  /// @return Status::ok(); refused/`campaign.completed` when completed,
  /// refused/`campaign.terminated` when already terminated, or the simulation shutdown
  /// status.
  [[nodiscard]] core::Status terminate();

  /// @brief Accepts one typed input command and executes one logical simulation tick.
  ///
  /// Pre-mutation validation order: lifecycle is active; input is a bounded lowercase
  /// token; current stage exists and has a transition for the input; every condition
  /// holds in stored order; every effect is applicable to a copy of state with counter
  /// bounds and overflow checks; transition target is an active stage or outcome. Only
  /// then is a pending transition staged and `Simulation::advance_tick()` invoked. The
  /// registered progression system creates one deterministic entity, commits the
  /// validated next state, increments the transition count and records optional trace
  /// events. If the tick succeeds and the target is an outcome, lifecycle becomes
  /// `completed`; otherwise it stays `active`.
  ///
  /// @param input Command token; caller-owned and copied only when tracing or pending
  /// transition staging requires it.
  /// @return Status::ok(); refused/`campaign.paused`, `campaign.completed`,
  /// `campaign.terminated`, `campaign.unknown_input` or `campaign.condition_unmet`;
  /// validation/`content.invalid_campaign_definition` for malformed input,
  /// `campaign.counter_out_of_range` for a failed effect bound/overflow check,
  /// `campaign.invalid_state` for inconsistent resolved content, or a simulation tick
  /// status. Every returned refusal before tick execution leaves campaign state, clock
  /// and entities unchanged.
  [[nodiscard]] core::Status submit_input(std::string_view input);

  /// @brief Begins an explicit campaign/field-to-battle handover.
  ///
  /// While a handover is active the campaign refuses input, field commands, ticks and
  /// snapshots. Field entities, actor handles, pending scene commands and pending
  /// interaction observations are retained untouched and suspended for explicit resume.
  /// @param provider Battle provider profile identity.
  /// @param encounter Encounter local identity inside that profile.
  /// @param seed Deterministic battle seed recorded in the handover description.
  /// @param out Receives the handover description only on success.
  /// @return Status::ok(); refused/`campaign.battle_active` when a handover is active,
  /// `campaign.paused`/`campaign.completed`/`campaign.terminated` when not active,
  /// `campaign.field_runtime_unavailable` without a field world,
  /// `campaign.battle_provider_missing` for an unknown provider or
  /// `campaign.battle_encounter_missing` for an undeclared encounter.
  [[nodiscard]] core::Status begin_battle_handover(const content::ContentId& provider,
                                                   const content::ContentId& encounter, std::uint64_t seed,
                                                   battle::FieldBattleHandover& out);

  /// @brief Applies a completed battle outcome and clears an active handover.
  /// @param outcome Completed battle outcome.
  /// @return Status::ok(); battle outcome validation statuses; refused/
  /// `campaign.battle_outcome_applied` for duplicate battle token; campaign lifecycle
  /// refusals; `campaign.no_battle_handover` without an active handover. No campaign
  /// state changes when validation fails.
  [[nodiscard]] core::Status finish_battle_handover(const battle::BattleOutcome& outcome);

  /// @brief Cancels an active handover without applying any battle outcome.
  /// @return Status::ok(); refused/`campaign.no_battle_handover` when none is active.
  [[nodiscard]] core::Status cancel_battle_handover();

  /// @brief Applies a battle outcome directly without requiring an active handover.
  /// @param outcome Completed battle outcome.
  /// @return Status::ok(); refused/`campaign.battle_outcome_applied` for duplicate token,
  /// campaign lifecycle refusals; validation for unknown or out-of-bounds references.
  [[nodiscard]] core::Status apply_battle_outcome(const battle::BattleOutcome& outcome);

  /// @brief Reports whether an explicit battle handover is active.
  [[nodiscard]] bool battle_handover_active() const noexcept;
  /// @brief Returns the active handover description, or empty when none is active.
  [[nodiscard]] const std::optional<battle::FieldBattleHandover>& battle_handover() const noexcept;
  /// @brief Returns persistent battle-facing roster/counter/outcome state for inspection.
  [[nodiscard]] const battle::BattleCampaignState& battle_campaign_state() const noexcept;
  /// @brief Evaluates one mapped battle semantic observation through the owned presentation session.
  /// @param observation Battle observation to map and evaluate.
  /// @param logical_tick Authoritative logical tick at observation time.
  /// @param scene_key Logical presentation scene key.
  /// @param out Optional receiver for the evaluated presentation frame.
  /// @return Status::ok(); refused/`campaign.presentation_unavailable`; presentation statuses.
  [[nodiscard]] core::Status evaluate_battle_presentation(const battle::BattleObservation& observation,
                                                          std::uint64_t logical_tick, std::string scene_key,
                                                          presentation::PresentationFrame* out = nullptr);

  /// @brief Captures complete in-memory campaign and simulation state.
  /// @param out Receives the snapshot only on success; unchanged on error.
  /// @return Status::ok(); refused/`campaign.terminated` for a terminated session,
  /// refused/`campaign.execution_state_unsupported` when an event runtime exists because
  /// suspended execution and continuation state cannot be omitted, or the simulation
  /// snapshot status. Allowed while active, paused or completed without an event runtime.
  [[nodiscard]] core::Status snapshot(CampaignSessionSnapshot& out) const;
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
  /// @return Status::ok(); refused/`campaign.completed` or `campaign.terminated` for a
  /// completed or terminated session; refused/`campaign.execution_state_unsupported` when
  /// an event runtime exists; validation/`campaign.snapshot_mismatch` for a different
  /// campaign or content revision; validation/`campaign.invalid_snapshot` for an invalid
  /// snapshot lifecycle or campaign state; simulation restore statuses.
  [[nodiscard]] core::Status restore(const CampaignSessionSnapshot& snapshot);

  /// @brief Computes a canonical semantic fingerprint on demand.
  /// @return FNV-1a 64 fingerprint of canonical campaign state text covering campaign
  /// identity, resolved content revision, seed, lifecycle, current stage, outcome and
  /// success, transition count, counters, flags and the owned simulation semantic state
  /// fingerprint. Excludes trace data, filesystem paths, pointers and provenance.
  [[nodiscard]] std::uint64_t semantic_fingerprint() const;

  /// @brief Returns the owned simulation for read-only inspection.
  [[nodiscard]] const sim::Simulation& simulation() const noexcept;
  /// @brief Returns the owned entity store for read-only inspection.
  [[nodiscard]] const sim::EntityStore& entities() const noexcept;
  /// @brief Returns retained diagnostic trace events from the owned simulation.
  [[nodiscard]] const std::vector<sim::TraceEvent>& trace() const noexcept;
  /// @brief Formats the retained trace as canonical text.
  /// @return Deterministic trace text; empty when tracing is disabled or cleared.
  [[nodiscard]] std::string trace_text() const;
  /// @brief Returns the FNV-1a 64 fingerprint of the retained trace text.
  [[nodiscard]] std::uint64_t trace_fingerprint() const;

private:
  struct PendingTransition final
  {
    content::ContentId target{};
    bool target_is_outcome{false};
    bool outcome_success{false};
    std::vector<CampaignStateCounter> next_counters{};
    std::vector<CampaignStateFlag> next_flags{};
    std::string trace_input{};
  };

  CampaignSession(std::shared_ptr<const content::ResolvedContent> resolved_content, content::ContentId campaign_id,
                  std::string content_revision, std::uint64_t seed, content::ContentId current_stage,
                  std::vector<CampaignStateCounter> counters, std::vector<CampaignStateFlag> flags);

  [[nodiscard]] core::Status run_progression_system(sim::SimulationContext& context);
  [[nodiscard]] core::Status write_script_counter(const content::ContentId& id, std::int64_t value);
  [[nodiscard]] core::Status write_script_flag(const content::ContentId& id, bool value);
  static core::Status read_counter_callback(void* context, const content::ContentId& id, std::int64_t& out);
  static core::Status read_flag_callback(void* context, const content::ContentId& id, bool& out);
  static core::Status write_counter_callback(void* context, const content::ContentId& id, std::int64_t value);
  static core::Status write_flag_callback(void* context, const content::ContentId& id, bool value);
  static core::Status actor_info_callback(void* context, sim::EntityId actor, sim::EntityPayload& payload,
                                          bool& has_payload);
  static core::Status field_place_callback(void* context, std::string& out);
  static core::Status field_leader_callback(void* context, std::int32_t& x, std::int32_t& y, std::uint64_t& steps);
  static core::Status field_object_solid_callback(void* context, std::string_view object, bool& out);
  static core::Status field_object_present_callback(void* context, std::string_view object, bool& out);
  static core::Status field_actor_present_callback(void* context, std::string_view actor, bool& out);
  static core::Status field_set_object_solid_callback(void* context, std::string_view object, bool solid);
  [[nodiscard]] core::Status submit_field_interaction(bool actor_target, std::string_view name,
                                                      const content::ContentId& event_id, sim::EntityId target);
  [[nodiscard]] core::Status field_command_refusal() const;
  [[nodiscard]] core::Status refresh_presentation();
  [[nodiscard]] core::Status battle_handover_refusal() const;
  static core::Status presentation_emit_callback(void* context, std::string_view key);

  std::shared_ptr<const content::ResolvedContent> content_{};
  content::ContentId campaign_id_{};
  std::string content_revision_{};
  std::uint64_t seed_{0};
  CampaignLifecycle lifecycle_{CampaignLifecycle::active};
  content::ContentId current_stage_{};
  std::optional<content::ContentId> outcome_{};
  std::optional<bool> outcome_success_{};
  std::vector<CampaignStateCounter> counters_{};
  std::vector<CampaignStateFlag> flags_{};
  std::uint64_t transition_count_{0};
  sim::Simulation simulation_{};
  std::unique_ptr<field::FieldRuntime> field_runtime_{};
  std::unique_ptr<scripting::EventRuntime> event_runtime_{};
  std::unique_ptr<presentation::PresentationSession> presentation_session_{};
  std::optional<presentation::PresentationFrame> last_presentation_frame_{};
  std::vector<std::string> pending_presentation_signals_{};
  std::string presentation_focus_{};
  presentation::PresentationLimits presentation_limits_{};
  std::optional<PendingTransition> pending_{};
  field::FieldInteractionOutcome last_field_interaction_{};
  std::optional<battle::FieldBattleHandover> active_handover_{};
  battle::BattleCampaignState battle_state_{};
};

/// @brief Maps one battle semantic observation onto the logical presentation observation contract.
/// @param observation Battle observation; carries no runtime handles.
/// @param logical_tick Authoritative logical tick.
/// @param scene_key Logical presentation scene key.
/// @return Caller-owned presentation observation with one semantic entity and bounded signals.
[[nodiscard]] presentation::PresentationObservation
map_battle_presentation_observation(const battle::BattleObservation& observation, std::uint64_t logical_tick,
                                    std::string scene_key);

} // namespace ct::campaign
