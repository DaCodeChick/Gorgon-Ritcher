#include <ct/content/composition.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace ct::content
{

namespace
{

core::Status validate_reference_fields(const std::optional<ContentReference>& reference, const ContentLimits& limits)
{
  if (!reference.has_value())
    return core::Status::ok();
  const ContentReference& value = *reference;
  if (!value.expected_family.valid() || value.expected_family.value().size() > limits.max_family_length ||
      !value.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Composition operation contains a structurally invalid content reference");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::replace:
      return "replace";
    case CompositionOperationKind::overlay:
      return "overlay";
    case CompositionOperationKind::disable:
      return "disable";
    case CompositionOperationKind::remove:
      return "remove";
  }
  return "replace";
}

CompositionOperationKind operation_kind(const CompositionAction& action) noexcept
{
  if (std::holds_alternative<SyntheticTraitReplacement>(action) ||
      std::holds_alternative<SyntheticOptionReplacement>(action))
    return CompositionOperationKind::replace;
  if (std::holds_alternative<SyntheticTraitOverlay>(action) || std::holds_alternative<SyntheticOptionOverlay>(action))
    return CompositionOperationKind::overlay;
  if (std::holds_alternative<DisableOperation>(action))
    return CompositionOperationKind::disable;
  return CompositionOperationKind::remove;
}

core::Status validate_operation_shape(const ContentOperation& operation, const ContentLimits& limits)
{
  if (!operation.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Composition operation has an invalid target identity");
  }
  if (const auto* trait = std::get_if<SyntheticTraitReplacement>(&operation.action))
    return validate_content_label(trait->label, limits);
  if (const auto* option = std::get_if<SyntheticOptionReplacement>(&operation.action))
  {
    const core::Status label_status = validate_content_label(option->label, limits);
    if (!label_status)
      return label_status;
    return validate_reference_fields(option->trait, limits);
  }
  if (const auto* trait = std::get_if<SyntheticTraitOverlay>(&operation.action))
  {
    if (!trait->label.has_value() && !trait->magnitude.has_value())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Trait overlay for '" + operation.target.canonical() +
                                   "' must change at least one field");
    }
    if (trait->label.has_value())
      return validate_content_label(*trait->label, limits);
    return core::Status::ok();
  }
  if (const auto* option = std::get_if<SyntheticOptionOverlay>(&operation.action))
  {
    if (!option->label.has_value() && !option->value.has_value() && !option->set_trait.has_value() &&
        !option->clear_trait)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.canonical() +
                                   "' must change at least one field or the trait reference");
    }
    if (option->set_trait.has_value() && option->clear_trait)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.canonical() +
                                   "' cannot set and clear the trait reference simultaneously");
    }
    if (option->label.has_value())
    {
      const core::Status label_status = validate_content_label(*option->label, limits);
      if (!label_status)
        return label_status;
    }
    return validate_reference_fields(option->set_trait, limits);
  }
  return core::Status::ok();
}

} // namespace ct::content
