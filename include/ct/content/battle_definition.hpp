#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Typed authored gameplay-rule profile definitions.
namespace ct::content
{

/// @brief Canonical family name for authored battle rule profile definitions.
inline constexpr std::string_view kBattleProfileFamily = "battle.profile";

/// @brief Semantic local identity families used inside a battle profile.
inline constexpr std::string_view kBattleAttributeFamily = "battle.attribute";
/// @brief Semantic local identity family for status definitions.
inline constexpr std::string_view kBattleStatusFamily = "battle.status";
/// @brief Semantic local identity family for action definitions.
inline constexpr std::string_view kBattleActionFamily = "battle.action";
/// @brief Semantic local identity family for equipment definitions.
inline constexpr std::string_view kBattleEquipmentFamily = "battle.equipment";
/// @brief Semantic local identity family for character definitions.
inline constexpr std::string_view kBattleCharacterFamily = "battle.character";
/// @brief Semantic local identity family for encounter definitions.
inline constexpr std::string_view kBattleEncounterFamily = "battle.encounter";

/// @brief Supported battle scheduling policies.
enum class BattleScheduling : std::uint8_t
{
  /// Continuous readiness-gauge accumulation policy.
  atb,
  /// Round-based initiative ordering policy.
  round,
};

/// @brief Target cardinality and affiliation policy for an action.
enum class BattleTargetMode : std::uint8_t
{
  /// Exactly one living opponent.
  enemy,
  /// Exactly one living ally, including the actor.
  ally,
  /// The acting participant only.
  self,
  /// Every living opponent.
  all_enemies,
};

/// @brief Who chooses the action of an encounter participant.
enum class BattleController : std::uint8_t
{
  /// Host submits an action or the deterministic fallback chooses one.
  manual,
  /// The provider enemy-decision hook chooses an action and target.
  enemy,
};

/// @brief Status stacking behavior when the same status is applied again.
enum class BattleStacking : std::uint8_t
{
  /// Refresh duration and keep existing modifiers.
  refresh,
  /// Add an entry up to the engineering status limit.
  stack,
  /// Replace the existing entry and reset its duration.
  replace,
};

/// @brief Returns the canonical token of a scheduling policy.
[[nodiscard]] const char* to_string(BattleScheduling value) noexcept;
/// @brief Returns the canonical token of a target mode.
[[nodiscard]] const char* to_string(BattleTargetMode value) noexcept;
/// @brief Returns the canonical token of a controller policy.
[[nodiscard]] const char* to_string(BattleController value) noexcept;
/// @brief Returns the canonical token of a stacking policy.
[[nodiscard]] const char* to_string(BattleStacking value) noexcept;

/// @brief Attribute identity and signed delta pair.
struct BattleDelta final
{
  /// Local semantic attribute identity.
  ContentId attribute{};
  /// Signed adjustment amount.
  std::int64_t amount{0};
  friend bool operator==(const BattleDelta&, const BattleDelta&) = default;
};

/// @brief Ordered participant attribute declaration.
struct BattleAttributeDefinition final
{
  /// Local identity `battle.attribute/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Inclusive minimum.
  std::int64_t minimum{0};
  /// Inclusive maximum.
  std::int64_t maximum{0};
  /// Default initial value for participants that do not override it.
  std::int64_t initial{0};
  /// Whether reaching the minimum value marks the participant defeated.
  bool defeat_at_minimum{false};
  friend bool operator==(const BattleAttributeDefinition&, const BattleAttributeDefinition&) = default;
};

/// @brief Authored status effect declaration.
struct BattleStatusDefinition final
{
  /// Local identity `battle.status/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Positive duration in logical ticks.
  std::int64_t duration{1};
  /// Re-application policy.
  BattleStacking stacking{BattleStacking::refresh};
  /// Whether an active instance blocks action submission by its owner.
  bool prevents_action{false};
  /// Effective attribute modifiers while active.
  std::vector<BattleDelta> modifiers{};
  /// Periodic adjustments applied by the provider status hook.
  std::vector<BattleDelta> periodic{};
  friend bool operator==(const BattleStatusDefinition&, const BattleStatusDefinition&) = default;
};

/// @brief Authored action declaration.
struct BattleActionDefinition final
{
  /// Local identity `battle.action/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Ordered positive resource costs.
  std::vector<BattleDelta> costs{};
  /// Native target eligibility policy.
  BattleTargetMode target_mode{BattleTargetMode::enemy};
  /// Ordered base adjustments applied to every selected target.
  std::vector<BattleDelta> base_deltas{};
  /// Optional status applied to every selected target.
  std::optional<ContentId> applies_status{};
  /// Positive duration for the applied status.
  std::int64_t status_turns{0};
  /// Movement request applied to the actor on resolution.
  std::int64_t move_dx{0};
  /// Movement request Y delta applied to the actor on resolution.
  std::int64_t move_dy{0};
  /// When positive, the engine draws a bounded battle-stream value in [0, bound).
  std::int64_t roll_bound{0};
  friend bool operator==(const BattleActionDefinition&, const BattleActionDefinition&) = default;
};

/// @brief Authored equipment declaration.
struct BattleEquipmentDefinition final
{
  /// Local identity `battle.equipment/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Slot token.
  std::string slot{};
  /// Attribute bonuses while equipped.
  std::vector<BattleDelta> bonuses{};
  friend bool operator==(const BattleEquipmentDefinition&, const BattleEquipmentDefinition&) = default;
};

/// @brief Authored character template.
struct BattleCharacterDefinition final
{
  /// Local identity `battle.character/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Base attribute overrides and additions; omitted attributes use their declaration default.
  std::vector<BattleDelta> attributes{};
  /// Available loadout actions in canonical order.
  std::vector<ContentId> actions{};
  /// Initially equipped equipment in canonical order.
  std::vector<ContentId> equipment{};
  /// Equipment slots the character accepts.
  std::vector<std::string> equipment_slots{};
  /// Free-form semantic tags used by authored policies and observations.
  std::vector<std::string> tags{};
  friend bool operator==(const BattleCharacterDefinition&, const BattleCharacterDefinition&) = default;
};

/// @brief Encounter participant declaration.
struct BattleEncounterParticipant final
{
  /// Encounter-local slot token, unique inside the encounter.
  std::string slot{};
  /// Referenced character template.
  ContentId character{};
  /// Team or affiliation token.
  std::string team{};
  /// Decision controller.
  BattleController controller{BattleController::manual};
  /// Initial logical battle position X.
  std::int64_t x{0};
  /// Initial logical battle position Y.
  std::int64_t y{0};
  /// Optional equipment override; empty uses the character defaults.
  std::vector<ContentId> equipment{};
  friend bool operator==(const BattleEncounterParticipant&, const BattleEncounterParticipant&) = default;
};

/// @brief Authored reward declaration backed by a campaign counter reference.
struct BattleRewardDefinition final
{
  /// Reward token unique inside the encounter.
  std::string token{};
  /// Typed reference to a campaign counter definition.
  ContentReference counter{};
  /// Base amount before provider reward hook calculation.
  std::int64_t base{0};
  /// Whether the reward amount also grants player-team progression experience.
  bool progression{false};
  friend bool operator==(const BattleRewardDefinition&, const BattleRewardDefinition&) = default;
};

/// @brief Authored campaign consequence backed by a campaign flag reference.
struct BattleConsequenceDefinition final
{
  /// Consequence token unique inside the encounter.
  std::string token{};
  /// Typed reference to a campaign flag definition.
  ContentReference flag{};
  /// Flag value when the provider hook accepts the consequence.
  bool value{true};
  friend bool operator==(const BattleConsequenceDefinition&, const BattleConsequenceDefinition&) = default;
};

/// @brief Authored encounter composition and initiation template.
struct BattleEncounterDefinition final
{
  /// Local identity `battle.encounter/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Ordered participant declarations.
  std::vector<BattleEncounterParticipant> participants{};
  /// Ordered reward declarations.
  std::vector<BattleRewardDefinition> rewards{};
  /// Ordered consequence declarations.
  std::vector<BattleConsequenceDefinition> consequences{};
  friend bool operator==(const BattleEncounterDefinition&, const BattleEncounterDefinition&) = default;
};

/// @brief Provider hook name bound to a Luau function identifier.
struct BattleHookBinding final
{
  /// Catalog hook name.
  std::string hook{};
  /// Function identifier in the provider script.
  std::string function{};
  friend bool operator==(const BattleHookBinding&, const BattleHookBinding&) = default;
};

/// @brief Declared terminal outcome token.
struct BattleOutcomeDefinition final
{
  /// Outcome token returned by the victory hook; `continue` is reserved.
  std::string token{};
  /// Whether the outcome counts as success for progression and presentation.
  bool success{true};
  friend bool operator==(const BattleOutcomeDefinition&, const BattleOutcomeDefinition&) = default;
};

/// @brief Complete authored gameplay-rule profile including provider, content and encounters.
struct BattleProfileDefinition final
{
  /// Profile/provider identity `battle.profile/<token>`.
  ContentId id{};
  /// Display label.
  std::string label{};
  /// Description.
  std::string description{};
  /// Positive provider contract version.
  std::uint32_t provider_version{1};
  /// Provider behavior script.
  ContentReference script{};
  /// Free-form provider implementation tag for diagnostics.
  std::string provider_tag{};
  /// Authored team token that receives progression grants.
  std::string player_team{"party"};
  /// Scheduling policy.
  BattleScheduling scheduling{BattleScheduling::atb};
  /// Readiness threshold for ATB or minimum initiative for round scheduling.
  std::int64_t ready_threshold{100};
  /// Readiness retained after an action under ATB scheduling.
  std::int64_t ready_reset{0};
  /// Initial readiness before the initialize hook adjustment.
  std::int64_t initial_readiness{0};
  /// Authored party active-participant limit.
  std::uint32_t party_max_active{3};
  /// Experience required per level increase.
  std::int64_t progression_xp_per_level{100};
  /// Attribute incremented on level increase.
  ContentId progression_attribute{};
  /// Hook bindings sorted by hook name.
  std::vector<BattleHookBinding> hooks{};
  /// Terminal outcome declarations sorted by token.
  std::vector<BattleOutcomeDefinition> outcomes{};
  /// Attribute declarations sorted by identity.
  std::vector<BattleAttributeDefinition> attributes{};
  /// Status declarations sorted by identity.
  std::vector<BattleStatusDefinition> statuses{};
  /// Action declarations sorted by identity.
  std::vector<BattleActionDefinition> actions{};
  /// Equipment declarations sorted by identity.
  std::vector<BattleEquipmentDefinition> equipment{};
  /// Character declarations sorted by identity.
  std::vector<BattleCharacterDefinition> characters{};
  /// Encounter declarations sorted by identity.
  std::vector<BattleEncounterDefinition> encounters{};
  friend bool operator==(const BattleProfileDefinition&, const BattleProfileDefinition&) = default;
};

/// @brief Returns the ordered catalog of supported rule-hook names.
[[nodiscard]] const std::vector<std::string_view>& battle_hook_catalog() noexcept;

/// @brief Validates structural shape and local references of a battle profile definition.
/// @param definition Profile to validate.
/// @param limits Content length limits.
/// @return Status::ok() or a structured validation status.
[[nodiscard]] core::Status validate_battle_profile(const BattleProfileDefinition& definition,
                                                   const struct ContentLimits& limits);

/// @brief Sorts unordered collections into canonical form while preserving semantic order fields.
void normalize_battle_profile(BattleProfileDefinition& definition);

} // namespace ct::content
