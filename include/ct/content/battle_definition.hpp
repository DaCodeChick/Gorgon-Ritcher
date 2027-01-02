#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Typed authored gameplay-rule profile definitions.
namespace CT::Content
{

/// @brief Canonical family name for authored battle rule profile definitions.
inline constexpr std::string_view BattleProfileFamily = "battle.profile";

/// @brief Semantic local identity families used inside a battle profile.
inline constexpr std::string_view BattleAttributeFamily = "battle.attribute";
/// @brief Semantic local identity family for status definitions.
inline constexpr std::string_view BattleStatusFamily = "battle.status";
/// @brief Semantic local identity family for action definitions.
inline constexpr std::string_view BattleActionFamily = "battle.action";
/// @brief Semantic local identity family for equipment definitions.
inline constexpr std::string_view BattleEquipmentFamily = "battle.equipment";
/// @brief Semantic local identity family for character definitions.
inline constexpr std::string_view BattleCharacterFamily = "battle.character";
/// @brief Semantic local identity family for encounter definitions.
inline constexpr std::string_view BattleEncounterFamily = "battle.encounter";

/// @brief Supported battle scheduling policies.
enum class BattleScheduling : std::uint8_t
{
  /// Continuous readiness-gauge accumulation policy.
  ATB,
  /// Round-based initiative ordering policy.
  Round,
};

/// @brief Target cardinality and affiliation policy for an action.
enum class BattleTargetMode : std::uint8_t
{
  /// Exactly one living opponent.
  Enemy,
  /// Exactly one living ally, including the actor.
  Ally,
  /// The acting participant only.
  Self,
  /// Every living opponent.
  AllEnemies,
};

/// @brief Who chooses the action of an encounter participant.
enum class BattleController : std::uint8_t
{
  /// Host submits an action or the deterministic fallback chooses one.
  Manual,
  /// The provider enemy-decision hook chooses an action and target.
  Enemy,
};

/// @brief Status stacking behavior when the same status is applied again.
enum class BattleStacking : std::uint8_t
{
  /// Refresh duration and keep existing modifiers.
  Refresh,
  /// Add an entry up to the engineering status limit.
  Stack,
  /// Replace the existing entry and reset its duration.
  Replace,
};

/// @brief Returns the canonical token of a scheduling policy.
[[nodiscard]] const char* ToString(BattleScheduling value) noexcept;
/// @brief Returns the canonical token of a target mode.
[[nodiscard]] const char* ToString(BattleTargetMode value) noexcept;
/// @brief Returns the canonical token of a controller policy.
[[nodiscard]] const char* ToString(BattleController value) noexcept;
/// @brief Returns the canonical token of a stacking policy.
[[nodiscard]] const char* ToString(BattleStacking value) noexcept;

/// @brief Attribute identity and signed delta pair.
struct BattleDelta final
{
  /// Local semantic attribute identity.
  ContentID attribute{};
  /// Signed adjustment amount.
  std::int64_t amount{0};
  friend bool operator==(const BattleDelta&, const BattleDelta&) = default;
};

/// @brief Ordered participant attribute declaration.
struct BattleAttributeDefinition final
{
  /// Local identity `battle.attribute/<token>`.
  ContentID id{};
  /// Display label.
  std::string label{};
  /// Inclusive minimum.
  std::int64_t minimum{0};
  /// Inclusive maximum.
  std::int64_t maximum{0};
  /// Default initial value for participants that do not override it.
  std::int64_t initial{0};
  /// Whether reaching the minimum value marks the participant defeated.
  bool defeatAtMinimum{false};
  friend bool operator==(const BattleAttributeDefinition&, const BattleAttributeDefinition&) = default;
};

/// @brief Authored status effect declaration.
struct BattleStatusDefinition final
{
  /// Local identity `battle.status/<token>`.
  ContentID id{};
  /// Display label.
  std::string label{};
  /// Positive duration in logical ticks.
  std::int64_t duration{1};
  /// Re-application policy.
  BattleStacking stacking{BattleStacking::Refresh};
  /// Whether an active instance blocks action submission by its owner.
  bool preventsAction{false};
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
  ContentID id{};
  /// Display label.
  std::string label{};
  /// Ordered positive resource costs.
  std::vector<BattleDelta> costs{};
  /// Native target eligibility policy.
  BattleTargetMode targetMode{BattleTargetMode::Enemy};
  /// Ordered base adjustments applied to every selected target.
  std::vector<BattleDelta> baseDeltas{};
  /// Optional status applied to every selected target.
  std::optional<ContentID> appliesStatus{};
  /// Positive duration for the applied status.
  std::int64_t statusTurns{0};
  /// Movement request applied to the actor on resolution.
  std::int64_t moveDx{0};
  /// Movement request Y delta applied to the actor on resolution.
  std::int64_t moveDy{0};
  /// When positive, the engine draws a bounded battle-stream value in [0, bound).
  std::int64_t rollBound{0};
  friend bool operator==(const BattleActionDefinition&, const BattleActionDefinition&) = default;
};

/// @brief Authored equipment declaration.
struct BattleEquipmentDefinition final
{
  /// Local identity `battle.equipment/<token>`.
  ContentID id{};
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
  ContentID id{};
  /// Display label.
  std::string label{};
  /// Base attribute overrides and additions; omitted attributes use their declaration default.
  std::vector<BattleDelta> attributes{};
  /// Available loadout actions in canonical order.
  std::vector<ContentID> actions{};
  /// Initially equipped equipment in canonical order.
  std::vector<ContentID> equipment{};
  /// Equipment slots the character accepts.
  std::vector<std::string> equipmentSlots{};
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
  ContentID character{};
  /// Team or affiliation token.
  std::string team{};
  /// Decision controller.
  BattleController controller{BattleController::Manual};
  /// Initial logical battle position X.
  std::int64_t x{0};
  /// Initial logical battle position Y.
  std::int64_t y{0};
  /// Optional equipment override; empty uses the character defaults.
  std::vector<ContentID> equipment{};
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
  ContentID id{};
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
  ContentID id{};
  /// Display label.
  std::string label{};
  /// Description.
  std::string description{};
  /// Positive provider contract version.
  std::uint32_t providerVersion{1};
  /// Provider behavior script.
  ContentReference script{};
  /// Free-form provider implementation tag for diagnostics.
  std::string providerTag{};
  /// Authored team token that receives progression grants.
  std::string playerTeam{"party"};
  /// Scheduling policy.
  BattleScheduling scheduling{BattleScheduling::ATB};
  /// Readiness threshold for ATB or minimum initiative for round scheduling.
  std::int64_t readyThreshold{100};
  /// Readiness retained after an action under ATB scheduling.
  std::int64_t readyReset{0};
  /// Initial readiness before the initialize hook adjustment.
  std::int64_t initialReadiness{0};
  /// Authored party active-participant limit.
  std::uint32_t partyMaxActive{3};
  /// Experience required per level increase.
  std::int64_t progressionXpPerLevel{100};
  /// Attribute incremented on level increase.
  ContentID progressionAttribute{};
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
[[nodiscard]] const std::vector<std::string_view>& BattleHookCatalog() noexcept;

/// @brief Validates structural shape and local references of a battle profile definition.
/// @param definition Profile to validate.
/// @param limits Content length limits.
/// @return Status::Ok() or a structured validation status.
[[nodiscard]] Core::Status ValidateBattleProfile(const BattleProfileDefinition& definition,
                                                 const struct ContentLimits& limits);

/// @brief Sorts unordered collections into canonical form while preserving semantic order fields.
void NormalizeBattleProfile(BattleProfileDefinition& definition);

} // namespace CT::Content
