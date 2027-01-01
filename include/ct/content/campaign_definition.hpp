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
namespace ct::content
{

/// @brief Canonical family name for campaign launch definitions.
inline constexpr std::string_view kCampaignDefinitionFamily = "campaign.definition";
/// @brief Canonical family name for campaign bootstrap definitions.
inline constexpr std::string_view kCampaignBootstrapFamily = "campaign.bootstrap";
/// @brief Canonical family name for campaign counter declarations.
inline constexpr std::string_view kCampaignCounterFamily = "campaign.counter";
/// @brief Canonical family name for campaign flag declarations.
inline constexpr std::string_view kCampaignFlagFamily = "campaign.flag";
/// @brief Canonical family name for campaign progression stages.
inline constexpr std::string_view kCampaignStageFamily = "campaign.stage";
/// @brief Canonical family name for terminal campaign outcomes.
inline constexpr std::string_view kCampaignOutcomeFamily = "campaign.outcome";

/// @brief Comparison kind of a typed campaign transition condition.
enum class CampaignConditionKind : std::uint8_t
{
  /// Current counter value must be greater than or equal to the threshold.
  counter_at_least,
  /// Current counter value must be less than or equal to the threshold.
  counter_at_most,
  /// Current counter value must equal the threshold.
  counter_equals,
  /// Current flag value must equal `value` (`0` or `1`).
  flag_equals,
};

/// @brief Returns the canonical lowercase condition kind name.
/// @param kind Condition kind.
/// @return Stable static string such as `"counter_at_least"`.
[[nodiscard]] const char* to_string(CampaignConditionKind kind) noexcept;

/// @brief Typed condition evaluated against mutable campaign state before a transition.
///
/// The expected family of `target` is derived from `kind`: counter conditions require
/// `campaign.counter` and flag conditions require `campaign.flag`. `value` is the counter
/// threshold or the expected flag value (`0` or `1`). Conditions of one transition are a
/// conjunction and carry no side effects.
struct CampaignCondition final
{
  /// Comparison kind.
  CampaignConditionKind kind{CampaignConditionKind::counter_at_least};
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
  counter_add,
  /// Sets a counter to an absolute value within its declared range.
  counter_set,
  /// Sets a flag to false (`0`) or true (`1`).
  flag_set,
};

/// @brief Returns the canonical lowercase effect kind name.
/// @param kind Effect kind.
/// @return Stable static string such as `"counter_add"`.
[[nodiscard]] const char* to_string(CampaignEffectKind kind) noexcept;

/// @brief Typed state change applied in authored order during an accepted transition.
///
/// The expected family of `target` is derived from `kind`: counter effects require
/// `campaign.counter` and flag effects require `campaign.flag`. Effects are applied only
/// after all transition conditions succeeded, all effects were validated against the
/// resulting state, and the enclosing simulation tick can commit.
struct CampaignEffect final
{
  /// Effect kind.
  CampaignEffectKind kind{CampaignEffectKind::counter_add};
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
/// The identity must use family `campaign.definition`. `profile_name` and `root_packages`
/// select the content profile resolved for launching the campaign; `bootstrap` references
/// a `campaign.bootstrap` definition that establishes initial campaign state. Campaign
/// identity is semantic content identity and is independent of filesystem paths or
/// process-global state.
struct CampaignDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Bounded description; may be empty.
  std::string description{};
  /// Resolution profile name used when resolving the campaign content.
  std::string profile_name{};
  /// Explicit selected root package identities; normalized to sorted unique order.
  std::vector<PackageId> root_packages{};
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
/// The identity must use family `campaign.bootstrap`. `initial_stage` references the
/// starting `campaign.stage`. Counters and flags not listed keep their declaration
/// defaults (counter `initial_value` and flag `false`). Listed entries must not duplicate
/// a target.
struct CampaignBootstrapDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Typed reference to the initial campaign stage.
  ContentReference initial_stage{};
  /// Optional typed reference to an active field-world definition.
  std::optional<ContentReference> field_world{};
  /// Optional typed reference to the campaign presentation show definition.
  std::optional<ContentReference> presentation{};
  /// Explicit initial counter overrides.
  std::vector<CampaignCounterInitial> initial_counters{};
  /// Explicit initial flag overrides.
  std::vector<CampaignFlagInitial> initial_flags{};

  friend bool operator==(const CampaignBootstrapDefinition&, const CampaignBootstrapDefinition&) = default;
};

/// @brief Bounded signed campaign counter declaration.
///
/// The identity must use family `campaign.counter`. `minimum <= maximum` and
/// `initial_value` must lie within `[minimum, maximum]`. Runtime effects preserve the
/// declared range with overflow checking.
struct CampaignCounterDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Inclusive minimum allowed value.
  std::int64_t minimum{0};
  /// Inclusive maximum allowed value.
  std::int64_t maximum{0};
  /// Default initial value used when bootstrap does not override it.
  std::int64_t initial_value{0};

  friend bool operator==(const CampaignCounterDefinition&, const CampaignCounterDefinition&) = default;
};

/// @brief Boolean campaign flag declaration.
///
/// The identity must use family `campaign.flag`. Flags default to false unless bootstrap
/// sets them explicitly or an accepted transition effect changes them.
struct CampaignFlagDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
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
  ContentId id{};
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
  ContentId id{};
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
/// @return Status::ok(); validation/`content.invalid_description` when oversized or
/// containing ASCII control bytes.
[[nodiscard]] core::Status validate_content_description(std::string_view description, const ContentLimits& limits = {});

/// @brief Validates a campaign input command token.
/// @param input Candidate input token; lowercase letter followed by lowercase letters,
/// digits or underscores.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_campaign_definition` for an invalid
/// token.
[[nodiscard]] core::Status validate_campaign_input(std::string_view input, const ContentLimits& limits = {});

/// @brief Validates campaign definition payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param profile_name Resolution profile name.
/// @param root_packages Explicit root package identities.
/// @param bootstrap Typed bootstrap reference.
/// @param limits Structural and count limits.
/// @return Status::ok() or a validation/resource_exhausted status describing the first
/// malformed field, duplicate root, invalid profile name or wrong reference family.
[[nodiscard]] core::Status validate_campaign_definition_payload(std::string_view label, std::string_view description,
                                                                std::string_view profile_name,
                                                                const std::vector<PackageId>& root_packages,
                                                                const ContentReference& bootstrap,
                                                                const ContentLimits& limits = {});

/// @brief Validates campaign bootstrap payload fields (excluding identity/family).
/// @param label Display label.
/// @param initial_stage Typed reference to the initial stage.
/// @param initial_counters Explicit initial counter entries.
/// @param initial_flags Explicit initial flag entries.
/// @param limits Structural and count limits.
/// @param field_world Optional typed reference to a field world definition.
/// @param presentation Optional typed reference to a presentation show definition.
/// @return Status::ok() or a validation/resource_exhausted status.
[[nodiscard]] core::Status validate_campaign_bootstrap_payload(
  std::string_view label, const ContentReference& initial_stage,
  const std::vector<CampaignCounterInitial>& initial_counters, const std::vector<CampaignFlagInitial>& initial_flags,
  const ContentLimits& limits = {}, const std::optional<ContentReference>& field_world = {},
  const std::optional<ContentReference>& presentation = {});

/// @brief Validates campaign counter payload fields (excluding identity/family).
/// @param label Display label.
/// @param minimum Inclusive minimum.
/// @param maximum Inclusive maximum.
/// @param initial_value Default initial value.
/// @param limits Structural limits.
/// @return Status::ok(); validation/`content.invalid_campaign_definition` when
/// `minimum > maximum` or `initial_value` is outside the range.
[[nodiscard]] core::Status validate_campaign_counter_payload(std::string_view label, std::int64_t minimum,
                                                             std::int64_t maximum, std::int64_t initial_value,
                                                             const ContentLimits& limits = {});

/// @brief Validates campaign flag payload fields (excluding identity/family).
/// @param label Display label.
/// @param limits Structural limits.
/// @return Status::ok() or label validation error.
[[nodiscard]] core::Status validate_campaign_flag_payload(std::string_view label, const ContentLimits& limits = {});

/// @brief Validates campaign stage payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param transitions Input-driven transitions.
/// @param limits Structural and count limits.
/// @return Status::ok() or a validation/resource_exhausted status describing an invalid
/// input, duplicate transition input, malformed condition/effect reference or invalid
/// target reference.
[[nodiscard]] core::Status validate_campaign_stage_payload(std::string_view label, std::string_view description,
                                                           const std::vector<CampaignTransition>& transitions,
                                                           const ContentLimits& limits = {});

/// @brief Validates campaign outcome payload fields (excluding identity/family).
/// @param label Display label.
/// @param description Description; may be empty.
/// @param limits Structural limits.
/// @return Status::ok() or field validation error.
[[nodiscard]] core::Status validate_campaign_outcome_payload(std::string_view label, std::string_view description,
                                                             const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new typed campaign definition.
/// @param definition Campaign definition to validate.
/// @param limits Structural limits.
/// @return Status::ok(); validation/`content.definition_family_mismatch` when the identity
/// family does not match the payload variant, or the payload validation status.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignDefinition& definition,
                                                            const ContentLimits& limits = {});
/// @brief Validates a campaign bootstrap definition payload and family.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignBootstrapDefinition& definition,
                                                            const ContentLimits& limits = {});
/// @brief Validates a campaign counter definition payload and family.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignCounterDefinition& definition,
                                                            const ContentLimits& limits = {});
/// @brief Validates a campaign flag definition payload and family.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignFlagDefinition& definition,
                                                            const ContentLimits& limits = {});
/// @brief Validates a campaign stage definition payload and family.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignStageDefinition& definition,
                                                            const ContentLimits& limits = {});
/// @brief Validates a campaign outcome definition payload and family.
[[nodiscard]] core::Status validate_new_campaign_definition(const CampaignOutcomeDefinition& definition,
                                                            const ContentLimits& limits = {});

} // namespace ct::content
