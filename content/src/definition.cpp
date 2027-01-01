#include <ct/content/definition.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>

namespace ct::content
{

namespace
{

bool valid_label_chars(std::string_view label) noexcept
{
  for (const char character : label)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return false;
  }
  return true;
}

std::string label_excerpt(std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string result;
  const std::size_t limit = text.size() < 48u ? text.size() : 48u;
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value >= 0x20u && value <= 0x7Eu && value != '\\')
    {
      result.push_back(static_cast<char>(value));
    }
    else
    {
      result += "\\x";
      result.push_back(digits[(value >> 4u) & 0x0Fu]);
      result.push_back(digits[value & 0x0Fu]);
    }
  }
  if (text.size() > limit)
    result += "...";
  return result;
}

core::Status validate_reference_shape(const ContentReference& reference, const ContentLimits& limits)
{
  if (reference.expected_family.value().size() > limits.max_family_length || !reference.expected_family.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid expected family");
  }
  if (reference.target.canonical().size() >
        limits.max_namespace_length + limits.max_family_length + limits.max_local_name_length + 2u ||
      !reference.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid target identity");
  }
  return core::Status::ok();
}

} // namespace

const ContentId& definition_id(const SyntheticDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentId& { return value.id; }, definition);
}

const ContentId& definition_id(const ContentDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentId& { return value.id; }, definition);
}

std::string_view synthetic_family_name(const SyntheticDefinition& definition) noexcept
{
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
    return kSyntheticTraitFamily;
  return kSyntheticOptionFamily;
}

std::string_view definition_family_name(const ContentDefinition& definition) noexcept
{
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
    return kSyntheticTraitFamily;
  if (std::holds_alternative<SyntheticOptionDefinition>(definition))
    return kSyntheticOptionFamily;
  if (std::holds_alternative<CampaignDefinition>(definition))
    return kCampaignDefinitionFamily;
  if (std::holds_alternative<CampaignBootstrapDefinition>(definition))
    return kCampaignBootstrapFamily;
  if (std::holds_alternative<CampaignCounterDefinition>(definition))
    return kCampaignCounterFamily;
  if (std::holds_alternative<CampaignFlagDefinition>(definition))
    return kCampaignFlagFamily;
  if (std::holds_alternative<CampaignStageDefinition>(definition))
    return kCampaignStageFamily;
  if (std::holds_alternative<CampaignOutcomeDefinition>(definition))
    return kCampaignOutcomeFamily;
  if (std::holds_alternative<ScriptDefinition>(definition))
    return kScriptDefinitionFamily;
  return kEventDefinitionFamily;
}

core::Status validate_content_label(std::string_view label, const ContentLimits& limits)
{
  if (label.empty() || label.size() > limits.max_label_length || !valid_label_chars(label))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_label",
                               "Invalid content label '" + label_excerpt(label) +
                                 "': expected non-empty text without ASCII control bytes, within " +
                                 std::to_string(limits.max_label_length) + " bytes");
  }
  return core::Status::ok();
}

core::Status validate_new_definition(const SyntheticDefinition& definition, const ContentLimits& limits)
{
  const ContentId& id = definition_id(definition);
  if (!id.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  }
  if (id.family().value() != synthetic_family_name(definition))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' declares family '" + id.family().value() +
                                 "' but its typed payload family is '" +
                                 std::string(synthetic_family_name(definition)) + "'");
  }
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
  {
    const auto& trait = std::get<SyntheticTraitDefinition>(definition);
    return validate_content_label(trait.label, limits);
  }
  const auto& option = std::get<SyntheticOptionDefinition>(definition);
  const core::Status label_status = validate_content_label(option.label, limits);
  if (!label_status)
    return label_status;
  if (option.trait.has_value())
  {
    const core::Status reference_status = validate_reference_shape(*option.trait, limits);
    if (!reference_status)
      return reference_status;
  }
  return core::Status::ok();
}

core::Status validate_new_definition(const ContentDefinition& definition, const ContentLimits& limits)
{
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
    return validate_new_definition(SyntheticDefinition{*trait}, limits);
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
    return validate_new_definition(SyntheticDefinition{*option}, limits);
  if (const auto* campaign = std::get_if<CampaignDefinition>(&definition))
    return validate_new_campaign_definition(*campaign, limits);
  if (const auto* bootstrap = std::get_if<CampaignBootstrapDefinition>(&definition))
    return validate_new_campaign_definition(*bootstrap, limits);
  if (const auto* counter = std::get_if<CampaignCounterDefinition>(&definition))
    return validate_new_campaign_definition(*counter, limits);
  if (const auto* flag = std::get_if<CampaignFlagDefinition>(&definition))
    return validate_new_campaign_definition(*flag, limits);
  if (const auto* stage = std::get_if<CampaignStageDefinition>(&definition))
    return validate_new_campaign_definition(*stage, limits);
  if (const auto* outcome = std::get_if<CampaignOutcomeDefinition>(&definition))
    return validate_new_campaign_definition(*outcome, limits);
  if (const auto* script = std::get_if<ScriptDefinition>(&definition))
    return validate_new_script_definition(*script, limits);
  return validate_new_event_definition(std::get<EventDefinition>(definition), limits);
}

} // namespace ct::content
