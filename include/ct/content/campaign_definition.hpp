#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Typed campaign content families for campaign definitions, bootstrap state,
/// progression state and terminal outcomes.
namespace CT::Content
{

/// @brief Canonical family name for campaign launch definitions.
inline constexpr std::string_view CampaignDefinitionFamily = "campaign.definition";
/// @brief Canonical family name for campaign bootstrap definitions.
inline constexpr std::string_view CampaignBootstrapFamily = "campaign.bootstrap";
/// @brief Canonical family name for campaign counter declarations.
inline constexpr std::string_view CampaignCounterFamily = "campaign.counter";
/// @brief Canonical family name for campaign flag declarations.
inline constexpr std::string_view CampaignFlagFamily = "campaign.flag";
/// @brief Canonical family name for campaign progression stages.
inline constexpr std::string_view CampaignStageFamily = "campaign.stage";
/// @brief Canonical family name for terminal campaign outcomes.
inline constexpr std::string_view CampaignOutcomeFamily = "campaign.outcome";

/// @brief Comparison kind of a typed campaign transition condition.
enum class CampaignConditionKind : std::uint8_t
{
  /// Current counter value must be greater than or equal to the threshold.
  CounterAtLeast,
  /// Current counter value must be less than or equal to the threshold.
  CounterAtMost,
  /// Current counter value must equal the threshold.
  CounterEquals,
  /// Current flag value must equal `value` (`0` or `1`).
  FlagEquals,
};

/// @brief Returns the canonical lowercase condition kind name.
/// @param kind Condition kind.
/// @return Stable static string such as `"counter_at_least"`.
[[nodiscard]] const char* ToString(CampaignConditionKind kind) noexcept;

/// @brief Typed condition evaluated against mutable campaign state before a transition.
///
/// The expected family of `target` is derived from `kind`: counter conditions require
/// `campaign.counter` and flag conditions require `campaign.flag`. `value` is the counter
/// threshold or the expected flag value (`0` or `1`). Conditions of one transition are a
/// conjunction and carry no side effects.
struct CampaignCondition final
{
  /// Comparison kind.
  CampaignConditionKind kind{CampaignConditionKind::CounterAtLeast};
  /// Typed reference to a counter or flag definition.
  ContentReference target{};
  /// Threshold for counter conditions or `0`/`1` for `flag_equals`.
  std::int64_t value{0};

  friend bool operator==(const CampaignCondition&, const CampaignCondition&) = default;
};

/// @brief Kind of a typed campaign transition effect.
enum class CampaignEffectKind : std::uint8_t
{
  /// Adds a signed delta to a counter with range and overflow checking.
  CounterAdd,
  /// Sets a counter to an absolute value within its declared range.
  CounterSet,
  /// Sets a flag to false (`0`) or true (`1`).
  FlagSet,
};

/// @brief Returns the canonical lowercase effect kind name.
/// @param kind Effect kind.
/// @return Stable static string such as `"counter_add"`.
[[nodiscard]] const char* ToString(CampaignEffectKind kind) noexcept;

/// @brief Typed state change applied in authored order during an accepted transition.
///
/// The expected family of `target` is derived from `kind`: counter effects require
/// `campaign.counter` and flag effects require `campaign.flag`. Effects are applied only
/// after all transition conditions succeeded, all effects were validated against the
/// resulting state, and the enclosing simulation tick can commit.
struct CampaignEffect final
{
  /// Effect kind.
  CampaignEffectKind kind{CampaignEffectKind::CounterAdd};
  /// Typed reference to a counter or flag definition.
  ContentReference target{};
  /// Signed delta/absolute counter value or `0`/`1` for `flag_set`.
  std::int64_t value{0};

  friend bool operator==(const CampaignEffect&, const CampaignEffect&) = default;
};

/// @brief One typed input-driven transition from a campaign stage.
///
/// `input` is a bounded lowercase command token unique within its stage. `conditions` is
/// a conjunction evaluated before any state change. `effects` retain authored order
/// because later effects observe earlier ones. `target` references either a
/// `campaign.stage` (continue at that stage) or a `campaign.outcome` (complete session).
struct CampaignTransition final
{
  /// Command token accepted in the owning stage.
  std::string input{};
  /// Conditions that must all hold before the transition applies.
  std::vector<CampaignCondition> conditions{};
  /// Ordered state changes applied by the transition.
  std::vector<CampaignEffect> effects{};
  /// Typed reference to the destination stage or outcome.
  ContentReference target{};

  friend bool operator==(const CampaignTransition&, const CampaignTransition&) = default;
};

/// @brief Authored campaign definition: semantic identity, profile selection and bootstrap.
///
/// The identity must use family `campaign.definition`. `profileName` and `rootPackages`
/// select the content profile resolved for launching the campaign; `bootstrap` references
/// a `campaign.bootstrap` definition that establishes initial campaign state. Campaign
/// identity is semantic content identity and is independent of filesystem paths or
/// process-global state.
struct CampaignDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Bounded description; may be empty.
  std::string description{};
  /// Resolution profile name used when resolving the campaign content.
  std::string profileName{};
  /// Explicit selected root package identities; normalized to sorted unique order.
  std::vector<PackageID> rootPackages{};
  /// Typed reference to the campaign bootstrap definition.
  ContentReference bootstrap{};

  friend bool operator==(const CampaignDefinition&, const CampaignDefinition&) = default;
};

/// @brief Explicit initial value for one campaign counter.
struct CampaignCounterInitial final
{
  /// Typed reference to a `campaign.counter` definition.
  ContentReference counter{};
  /// Initial counter value; must lie within the referenced counter range.
  std::int64_t value{0};

  friend bool operator==(const CampaignCounterInitial&, const CampaignCounterInitial&) = default;
};

/// @brief Explicit initial value for one campaign flag.
struct CampaignFlagInitial final
{
  /// Typed reference to a `campaign.flag` definition.
  ContentReference flag{};
  /// Initial flag value.
  bool value{false};

  friend bool operator==(const CampaignFlagInitial&, const CampaignFlagInitial&) = default;
};

/// @brief Campaign bootstrap definition establishing initial stage and initial state.
///
/// The identity must use family `campaign.bootstrap`. `initialStage` references the
/// starting `campaign.stage`. Counters and flags not listed keep their declaration
/// defaults (counter `initialValue` and flag `false`). Listed entries must not duplicate
/// a target.
struct CampaignBootstrapDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Typed reference to the initial campaign stage.
  ContentReference initialStage{};
  /// Optional typed reference to an active field-world definition.
  std::optional<ContentReference> fieldWorld{};
  /// Optional typed reference to the campaign presentation show definition.
  std::optional<ContentReference> presentation{};
  /// Explicit initial counter overrides.
  std::vector<CampaignCounterInitial> initialCounters{};
  /// Explicit initial flag overrides.
  std::vector<CampaignFlagInitial> initialFlags{};

  friend bool operator==(const CampaignBootstrapDefinition&, const CampaignBootstrapDefinition&) = default;
};

/// @brief Bounded signed campaign counter declaration.
///
/// The identity must use family `campaign.counter`. `minimum <= maximum` and
/// `initialValue` must lie within `[minimum, maximum]`. Runtime effects preserve the
/// declared range with overflow checking.
struct CampaignCounterDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Inclusive minimum allowed value.
  std::int64_t minimum{0};
  /// Inclusive maximum allowed value.
  std::int64_t maximum{0};
  /// Default initial value used when bootstrap does not override it.
  std::int64_t initialValue{0};

  friend bool operator==(const CampaignCounterDefinition&, const CampaignCounterDefinition&) = default;
};

/// @brief Boolean campaign flag declaration.
///
/// The identity must use family `campaign.flag`. Flags default to false unless bootstrap
/// sets them explicitly or an accepted transition effect changes them.
struct CampaignFlagDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};

  friend bool operator==(const CampaignFlagDefinition&, const CampaignFlagDefinition&) = default;
};

/// @brief Authored progression stage with typed input-driven transitions.
///
/// The identity must use family `campaign.stage`. Each valid input token may occur in at
/// most one transition of a stage; transitions have no implicit fallback, ordering
/// precedence or automatic chaining. Empty transition lists are valid but accept no
/// input. Stages are not terminal; reaching a `campaign.outcome` completes the session.
struct CampaignStageDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Bounded description; may be empty.
  std::string description{};
  /// Input transitions; duplicate input tokens are rejected.
  std::vector<CampaignTransition> transitions{};

  friend bool operator==(const CampaignStageDefinition&, const CampaignStageDefinition&) = default;
};

/// @brief Terminal campaign outcome definition.
///
/// The identity must use family `campaign.outcome`. Entering an outcome completes the
/// campaign session; `success` records whether the outcome is a successful conclusion.
struct CampaignOutcomeDefinition final
{
  /// Semantic identity of this definition.
  ContentID id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Bounded description; may be empty.
  std::string description{};
  /// Whether this outcome is a successful conclusion.
  bool success{true};

  friend bool operator==(const CampaignOutcomeDefinition&, const CampaignOutcomeDefinition&) = default;
};

/// @brief Validates a bounded content description (may be empty).
/// @param description Candidate description.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_description` when oversized or
/// containing ASCII control bytes.
[[nodiscard]] Core::Status ValidateContentDescription(std::string_view description, const ContentLimits& limits = {});

/// @brief Validates a campaign input command token.
/// @param input Candidate input token; lowercase letter followed by lowercase letters,
/// digits or underscores.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_campaign_definition` for an invalid
/// token.
[[nodiscard]] Core::Status ValidateCampaignInput(std::string_view input, const ContentLimits& limits = {});

/// @brief Validates campaign definition payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param profileName Resolution profile name.
/// @param rootPackages Explicit root package identities.
/// @param bootstrap Typed bootstrap reference.
/// @param limits Structural and count limits.
/// @return Status::Ok() or a validation/resource_exhausted status describing the first
/// malformed field, duplicate root, invalid profile name or wrong reference family.
[[nodiscard]] Core::Status ValidateCampaignDefinitionPayload(std::string_view label, std::string_view description,
                                                             std::string_view profileName,
                                                             const std::vector<PackageID>& rootPackages,
                                                             const ContentReference& bootstrap,
                                                             const ContentLimits& limits = {});

/// @brief Validates campaign bootstrap payload fields (excluding identity/family).
/// @param label Display label.
/// @param initialStage Typed reference to the initial stage.
/// @param initialCounters Explicit initial counter entries.
/// @param initialFlags Explicit initial flag entries.
/// @param limits Structural and count limits.
/// @param fieldWorld Optional typed reference to a field world definition.
/// @param presentation Optional typed reference to a presentation show definition.
/// @return Status::Ok() or a validation/resource_exhausted status.
[[nodiscard]] Core::Status ValidateCampaignBootstrapPayload(std::string_view label,
                                                            const ContentReference& initialStage,
                                                            const std::vector<CampaignCounterInitial>& initialCounters,
                                                            const std::vector<CampaignFlagInitial>& initialFlags,
                                                            const ContentLimits& limits = {},
                                                            const std::optional<ContentReference>& fieldWorld = {},
                                                            const std::optional<ContentReference>& presentation = {});

/// @brief Validates campaign counter payload fields (excluding identity/family).
/// @param label Display label.
/// @param minimum Inclusive minimum.
/// @param maximum Inclusive maximum.
/// @param initialValue Default initial value.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.invalid_campaign_definition` when
/// `minimum > maximum` or `initialValue` is outside the range.
[[nodiscard]] Core::Status ValidateCampaignCounterPayload(std::string_view label, std::int64_t minimum,
                                                          std::int64_t maximum, std::int64_t initialValue,
                                                          const ContentLimits& limits = {});

/// @brief Validates campaign flag payload fields (excluding identity/family).
/// @param label Display label.
/// @param limits Structural limits.
/// @return Status::Ok() or label validation error.
[[nodiscard]] Core::Status ValidateCampaignFlagPayload(std::string_view label, const ContentLimits& limits = {});

/// @brief Validates campaign stage payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param transitions Input-driven transitions.
/// @param limits Structural and count limits.
/// @return Status::Ok() or a validation/resource_exhausted status describing an invalid
/// input, duplicate transition input, malformed condition/effect reference or invalid
/// target reference.
[[nodiscard]] Core::Status ValidateCampaignStagePayload(std::string_view label, std::string_view description,
                                                        const std::vector<CampaignTransition>& transitions,
                                                        const ContentLimits& limits = {});

/// @brief Validates campaign outcome payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param limits Structural limits.
/// @return Status::Ok() or field validation error.
[[nodiscard]] Core::Status ValidateCampaignOutcomePayload(std::string_view label, std::string_view description,
                                                          const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new typed campaign definition.
/// @param definition Campaign definition to validate.
/// @param limits Structural limits.
/// @return Status::Ok(); validation/`content.definition_family_mismatch` when the identity
/// family does not match the payload variant, or the payload validation status.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignDefinition& definition,
                                                         const ContentLimits& limits = {});
/// @brief Validates a campaign bootstrap definition payload and family.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignBootstrapDefinition& definition,
                                                         const ContentLimits& limits = {});
/// @brief Validates a campaign counter definition payload and family.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignCounterDefinition& definition,
                                                         const ContentLimits& limits = {});
/// @brief Validates a campaign flag definition payload and family.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignFlagDefinition& definition,
                                                         const ContentLimits& limits = {});
/// @brief Validates a campaign stage definition payload and family.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignStageDefinition& definition,
                                                         const ContentLimits& limits = {});
/// @brief Validates a campaign outcome definition payload and family.
[[nodiscard]] Core::Status ValidateNewCampaignDefinition(const CampaignOutcomeDefinition& definition,
                                                         const ContentLimits& limits = {});

} // namespace CT::Content
