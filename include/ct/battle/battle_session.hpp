#pragma once

#include <ct/content/battle_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/scripting/event_runtime.hpp>
#include <ct/scripting/rule_runtime.hpp>
#include <ct/sim/entity_store.hpp>
#include <ct/sim/simulation.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// @brief Generic deterministic battle simulation and replaceable rule-provider boundary.
namespace ct::battle
{

/// @brief Canonical battle lifecycle states.
enum class BattleLifecycle : std::uint8_t
{
  /// Battle initialized and accepting actions.
  active,
  /// Terminal outcome reached.
  completed,
  /// Provider or resource failure left the battle unusable.
  failed,
};

/// @brief Returns the canonical lowercase token of a lifecycle state.
[[nodiscard]] const char* to_string(BattleLifecycle value) noexcept;

/// @brief Independently justified engineering resource limits for one battle.
struct BattleLimits final
{
  /// Maximum battle participants accepted from one encounter.
  std::size_t max_participants{256};
  /// Maximum status entries on one participant.
  std::size_t max_statuses_per_participant{64};
  /// Maximum actions in one participant loadout.
  std::size_t max_actions_per_participant{128};
  /// Maximum attributes on one participant.
  std::size_t max_attributes_per_participant{128};
  /// Maximum staged pending actions across the battle.
  std::size_t max_pending_actions{256};
  /// Maximum logical ticks processed in one battle.
  std::size_t max_ticks{10000};
  /// Maximum rule-hook calls per logical tick.
  std::size_t max_hook_calls_per_tick{100000};
  /// Maximum flat [attribute-index, delta] pairs accepted from one hook output.
  std::size_t max_deltas_per_hook_output{256};
};

/// @brief Battle construction options.
struct BattleOptions final
{
  /// Explicit deterministic seed for the isolated `battle` RNG stream.
  std::uint64_t seed{1};
  /// Stable host-supplied battle identifier used in outcome tokens.
  std::string battle_id{"battle"};
  /// Enable bounded diagnostic tracing without changing semantics.
  bool enable_trace{false};
  /// Maximum retained trace events when tracing is enabled.
  std::size_t max_trace_events{1024};
  /// Script source files carried from content ingestion.
  std::vector<content::ScriptSource> script_sources{};
  /// Trusted host capability grants for the provider script.
  std::vector<scripting::CapabilityGrant> script_grants{};
  /// Rule-hook VM and invocation limits.
  scripting::RuleHookLimits hook_limits{};
  /// Native battle engineering limits.
  BattleLimits limits{};
};

/// @brief Local semantic attribute value view.
struct BattleAttributeValue final
{
  /// Attribute local identity.
  content::ContentId id{};
  /// Current stored base value.
  std::int64_t value{0};
  /// Effective value including equipment, status modifiers and derived hook delta.
  std::int64_t effective{0};
  friend bool operator==(const BattleAttributeValue&, const BattleAttributeValue&) = default;
};

/// @brief Active status view.
struct BattleStatusValue final
{
  /// Status local identity.
  content::ContentId id{};
  /// Remaining logical ticks.
  std::int64_t remaining{0};
  friend bool operator==(const BattleStatusValue&, const BattleStatusValue&) = default;
};

/// @brief Read-only semantic participant view copied from runtime components.
struct BattleParticipantInfo final
{
  /// Runtime entity handle owned by the battle simulation.
  sim::EntityId handle{};
  /// Stable participant index assigned at initialization.
  std::size_t index{0};
  /// Encounter-local slot token.
  std::string slot{};
  /// Character template identity.
  content::ContentId character{};
  /// Team or affiliation token.
  std::string team{};
  /// Decision controller.
  content::BattleController controller{content::BattleController::manual};
  /// Whether the participant is alive.
  bool alive{true};
  /// Logical battle position X.
  std::int64_t x{0};
  /// Logical battle position Y.
  std::int64_t y{0};
  /// Current readiness value or round initiative.
  std::int64_t readiness{0};
  /// Whether the participant acted in the current round.
  bool acted{false};
  /// Whether an action is staged for this participant.
  bool action_pending{false};
  /// Staged action identity when present.
  std::optional<content::ContentId> pending_action{};
  /// Ordered attributes.
  std::vector<BattleAttributeValue> attributes{};
  /// Ordered active statuses.
  std::vector<BattleStatusValue> statuses{};
  /// Equipped equipment identities in canonical order.
  std::vector<content::ContentId> equipment{};
  /// Available loadout actions in canonical order.
  std::vector<content::ContentId> actions{};
  /// Character semantic tags.
  std::vector<std::string> tags{};
  friend bool operator==(const BattleParticipantInfo&, const BattleParticipantInfo&) = default;
};

/// @brief Canonical reward value produced by a completed battle.
struct BattleReward final
{
  /// Reward declaration token.
  std::string token{};
  /// Typed campaign counter reference.
  content::ContentReference counter{};
  /// Final nonnegative amount.
  std::int64_t amount{0};
  friend bool operator==(const BattleReward&, const BattleReward&) = default;
};

/// @brief Campaign flag consequence accepted by the provider hook.
struct BattleConsequence final
{
  /// Consequence declaration token.
  std::string token{};
  /// Typed campaign flag reference.
  content::ContentReference flag{};
  /// Requested flag value.
  bool value{true};
  friend bool operator==(const BattleConsequence&, const BattleConsequence&) = default;
};

/// @brief Progression grant for one surviving player-team participant character.
struct BattleProgressionGrant final
{
  /// Character template identity.
  content::ContentId character{};
  /// Experience amount granted by progress-flagged rewards.
  std::int64_t experience{0};
  friend bool operator==(const BattleProgressionGrant&, const BattleProgressionGrant&) = default;
};

/// @brief Semantic terminal battle outcome.
struct BattleOutcome final
{
  /// Deterministic duplicate-application prevention token.
  std::string battle_token{};
  /// Declared outcome token.
  std::string outcome{};
  /// Whether this outcome counts as success.
  bool success{false};
  /// Provider identity that produced the outcome.
  content::ContentId provider{};
  /// Encounter identity.
  content::ContentId encounter{};
  /// Ordered rewards.
  std::vector<BattleReward> rewards{};
  /// Ordered accepted campaign consequences.
  std::vector<BattleConsequence> consequences{};
  /// Ordered surviving player-team progression grants.
  std::vector<BattleProgressionGrant> progression{};
  friend bool operator==(const BattleOutcome&, const BattleOutcome&) = default;
};

/// @brief Semantic presentation observation emitted by battle progression.
struct BattleObservation final
{
  /// Canonical observation kind such as `battle.entry`, `battle.action_resolved`, `battle.completed`.
  std::string kind{};
  /// Optional semantic subject such as a participant slot or action identity.
  std::string subject{};
  /// Optional semantic key such as outcome token or target slot.
  std::string key{};
  /// Signed scalar detail such as damage amount or position coordinate.
  std::int64_t value{0};
  friend bool operator==(const BattleObservation&, const BattleObservation&) = default;
};

/// @brief Persistent campaign-style roster and applied-outcome ledger state.
///
/// This state is deliberately separate from battle-local mutable components. It is a
/// semantic in-memory state suitable for later persistence work, not a save format.
struct BattleCampaignState final
{
  /// Persistent roster entry keyed by character identity.
  struct RosterEntry final
  {
    /// Character identity.
    content::ContentId character{};
    /// Accumulated experience.
    std::int64_t experience{0};
    /// Current level attribute value.
    std::int64_t level{1};
    /// Persistent equipment identities.
    std::vector<content::ContentId> equipment{};
    friend bool operator==(const RosterEntry&, const RosterEntry&) = default;
  };
  /// Canonical roster entries sorted by character identity.
  std::vector<RosterEntry> roster{};
  /// Applied outcome tokens preventing duplicate rewards/consequences.
  std::vector<std::string> applied_outcomes{};
  /// Campaign counter adjustments resulting from applied outcomes.
  std::vector<std::pair<content::ContentId, std::int64_t>> counter_totals{};
  /// Campaign flags set by applied outcomes.
  std::vector<std::pair<content::ContentId, bool>> flag_values{};
  friend bool operator==(const BattleCampaignState&, const BattleCampaignState&) = default;
};

/// @brief Applies validated outcome rewards, progress and consequences to persistent state.
/// @param resolved Immutable resolved content used to validate campaign counter/flag targets and provider progression policy.
/// @param outcome Outcome to apply.
/// @param state Persistent state mutated only after full validation.
/// @return Status::ok(); refused/`battle.outcome_already_applied` for duplicate token;
/// validation/`battle.invalid_outcome` for unknown provider/encounter, invalid reward or
/// consequence reference, arithmetic overflow or bounds violation. No mutation on error.
[[nodiscard]] core::Status apply_battle_outcome(const content::ResolvedContent& resolved, const BattleOutcome& outcome,
                                                BattleCampaignState& state);

/// @brief Deterministic battle runtime owning EnTT-backed participants and isolated RNG.
///
/// Each session owns one `sim::Simulation`, one battle controller entity and one entity per
/// participant using native EnTT components. Runtime handles are owned by the session
/// simulation and must not be used with other sessions. Scripts are pure hooks executed
/// in a host-managed Luau VM and receive no engine handles or authoritative RNG. Ordinary
/// ticks allocate no whole-world snapshots. Explicit snapshot/restore of active battle
/// state is not supported and is refused by campaign-level snapshot integration.
class BattleSession final
{
public:
  BattleSession(const BattleSession&) = delete;
  BattleSession& operator=(const BattleSession&) = delete;
  BattleSession(BattleSession&&) = delete;
  BattleSession& operator=(BattleSession&&) = delete;
  ~BattleSession();

  /// @brief Creates and initializes one battle from immutable resolved content.
  /// @param resolved Immutable resolved content containing provider, script and encounters.
  /// @param provider_id Identity of an active `battle.profile` definition.
  /// @param encounter_id Local `battle.encounter` identity inside the provider profile.
  /// @param options Seed, limits, grants and trace configuration.
  /// @param out Receives the session only on success.
  /// @return Status::ok(); validation/`battle.provider_missing`, `battle.encounter_missing`,
  /// `battle.invalid_content`, `battle.hook_function_missing`, `battle.limit_exceeded`,
  /// `battle.arithmetic_overflow`; script runtime statuses for capability/script failure;
  /// resource_exhausted statuses from construction.
  [[nodiscard]] static core::Status create(std::shared_ptr<const content::ResolvedContent> resolved,
                                           const content::ContentId& provider_id,
                                           const content::ContentId& encounter_id, BattleOptions options,
                                           std::unique_ptr<BattleSession>& out);

  /// @brief Advances one deterministic logical tick.
  /// @return Status::ok(); refused/`battle.not_active` when not active; validation for
  /// provider/decision/resource errors; resource_exhausted/`battle.tick_limit_exceeded`
  /// when the configured tick bound is exhausted. Late failures retain tick mutations
  /// already applied; no transactional rollback is promised.
  [[nodiscard]] core::Status advance_tick();

  /// @brief Stages a validated action for a participant until its next scheduled turn.
  /// @param actor Live participant entity handle owned by this session.
  /// @param action Action identity present in the actor loadout.
  /// @param target Optional explicit live target participant handle.
  /// @return Status::ok(); validation/`battle.invalid_participant`, `battle.invalid_action`,
  /// `battle.invalid_target`, `battle.insufficient_resource`, `battle.limit_exceeded`,
  /// `battle.action_not_eligible`, `battle.action_already_pending`, `battle.arithmetic_overflow`;
  /// refused/`battle.not_active`, `battle.invalid_decision`.
  [[nodiscard]] core::Status submit_action(sim::EntityId actor, const content::ContentId& action,
                                           std::optional<sim::EntityId> target = std::nullopt);

  /// @brief Cancels a staged action for a participant.
  /// @return Status::ok(); validation/`battle.invalid_participant`, `battle.no_pending_action`;
  /// refused/`battle.not_active`.
  [[nodiscard]] core::Status cancel_action(sim::EntityId actor);

  /// @brief Requests an explicit battle-local movement through the provider movement hook.
  /// @param actor Live participant handle.
  /// @param dx Requested X delta.
  /// @param dy Requested Y delta.
  /// @return Status::ok(); validation/`battle.invalid_participant`, `battle.invalid_movement`;
  /// refused/`battle.movement_refused`, `battle.not_active`; provider hook statuses.
  [[nodiscard]] core::Status request_move(sim::EntityId actor, std::int64_t dx, std::int64_t dy);

  /// @brief Equips an authored equipment definition on a living participant.
  /// @param actor Live participant handle.
  /// @param equipment Equipment identity from the provider profile.
  /// @return Status::ok(); validation/`battle.invalid_participant`, `battle.unknown_equipment`,
  /// `battle.ineligible_equipment`, `battle.arithmetic_overflow`; refused/`battle.not_active`.
  [[nodiscard]] core::Status equip(sim::EntityId actor, const content::ContentId& equipment);

  /// @brief Returns the current lifecycle state.
  [[nodiscard]] BattleLifecycle lifecycle() const noexcept;
  /// @brief Returns the terminal outcome when completed.
  [[nodiscard]] const std::optional<BattleOutcome>& outcome() const noexcept;
  /// @brief Returns the provider/profile identity.
  [[nodiscard]] const content::ContentId& provider_id() const noexcept;
  /// @brief Returns the encounter identity.
  [[nodiscard]] const content::ContentId& encounter_id() const noexcept;
  /// @brief Returns the provider version.
  [[nodiscard]] std::uint32_t provider_version() const noexcept;
  /// @brief Returns the provider implementation tag.
  [[nodiscard]] std::string_view provider_tag() const noexcept;
  /// @brief Returns the completed logical tick count.
  [[nodiscard]] std::uint64_t tick() const noexcept;
  /// @brief Returns the current round index.
  [[nodiscard]] std::uint64_t round() const noexcept;
  /// @brief Returns participant count.
  [[nodiscard]] std::size_t participant_count() const noexcept;
  /// @brief Returns ordered participant views.
  [[nodiscard]] std::vector<BattleParticipantInfo> participants() const;
  /// @brief Returns one participant view by handle, or null when invalid/not owned.
  [[nodiscard]] std::optional<BattleParticipantInfo> participant(sim::EntityId handle) const;
  /// @brief Returns ordered semantic observations recorded by this session.
  [[nodiscard]] const std::vector<BattleObservation>& observations() const noexcept;
  /// @brief Returns rule-hook resource statistics.
  [[nodiscard]] scripting::RuleHookStats hook_stats() const;
  /// @brief Returns the owning deterministic simulation.
  [[nodiscard]] const sim::Simulation& simulation() const noexcept;
  /// @brief Returns the provider profile definition copied into this session.
  [[nodiscard]] const content::BattleProfileDefinition& profile() const noexcept;
  /// @brief Applies runtime trace configuration while not executing a tick.
  [[nodiscard]] core::Status configure_trace(bool enabled, std::size_t max_events);
  /// @brief Returns canonical deterministic semantic state text excluding trace data.
  [[nodiscard]] std::string semantic_text() const;
  /// @brief Returns FNV-1a 64 semantic fingerprint over `semantic_text()`.
  [[nodiscard]] std::uint64_t semantic_fingerprint() const;

private:
  /// @cond INTERNAL
  struct Impl;
  explicit BattleSession(std::unique_ptr<Impl> impl) noexcept;
  std::unique_ptr<Impl> impl_{};
  /// @endcond
};

/// @brief Explicit campaign/field-to-battle handover description.
///
/// Built at the campaign boundary and passed to a battle session by the caller. It carries
/// no presentation handles and grants no write access to campaign or field state.
struct FieldBattleHandover final
{
  /// Deterministic handover token.
  std::string token{};
  /// Battle provider identity.
  content::ContentId provider{};
  /// Encounter local identity.
  content::ContentId encounter{};
  /// Battle seed.
  std::uint64_t seed{0};
  /// Number of field actors retained and suspended while battle is active.
  std::size_t suspended_field_actors{0};
  /// Whether a field command was pending when battle began.
  bool field_command_pending{false};
  /// Whether an interaction observation was pending when battle began.
  bool field_interaction_pending{false};
  friend bool operator==(const FieldBattleHandover&, const FieldBattleHandover&) = default;
};

} // namespace ct::battle
