#include <ct/content/resolver.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::content
{

namespace
{

struct BaseEntry final
{
  const SyntheticDefinition* definition{nullptr};
  const ContentPackage* owner{nullptr};
};

struct Modifier final
{
  const ContentPackage* package{nullptr};
  const ContentOperation* operation{nullptr};
};

struct WorkingRecord final
{
  SyntheticDefinition definition{};
  DefinitionStatus status{DefinitionStatus::resolved};
  std::vector<CompositionHistoryEntry> history{};
};

using BaseMap = std::map<ContentId, BaseEntry>;
using ClosureMap = std::map<PackageId, std::set<PackageId>>;

std::string diagnostic_excerpt(std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  constexpr std::size_t limit = 48u;
  std::string result;
  const std::size_t count = text.size() < limit ? text.size() : limit;
  for (std::size_t index = 0; index < count; ++index)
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

void append_canonical_text(std::string& out, std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    switch (character)
    {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (value < 0x20u || value == 0x7Fu)
        {
          out += "\\x";
          out.push_back(digits[(value >> 4u) & 0x0Fu]);
          out.push_back(digits[value & 0x0Fu]);
        }
        else
        {
          out.push_back(character);
        }
        break;
    }
  }
}

void append_definition_line(std::string& out, const SyntheticDefinition& definition)
{
  out += "definition id=";
  out += definition_id(definition).canonical();
  out += " family=";
  out += synthetic_family_name(definition);
  if (const auto* trait = std::get_if<SyntheticTraitDefinition>(&definition))
  {
    out += " payload=trait label=";
    append_canonical_text(out, trait->label);
    out += " magnitude=";
    out += std::to_string(trait->magnitude);
  }
  else
  {
    const auto& option = std::get<SyntheticOptionDefinition>(definition);
    out += " payload=option label=";
    append_canonical_text(out, option.label);
    out += " value=";
    out += std::to_string(option.value);
    out += " trait=";
    if (option.trait.has_value())
    {
      out += option.trait->expected_family.value();
      out += '@';
      out += option.trait->target.canonical();
    }
    else
    {
      out += "none";
    }
  }
  out += '\n';
}

bool valid_profile_name(std::string_view name, const ContentLimits& limits) noexcept
{
  if (name.empty() || name.size() > limits.max_profile_name_length)
    return false;
  if (name.front() < 'a' || name.front() > 'z')
    return false;
  for (std::size_t index = 1; index < name.size(); ++index)
  {
    const char character = name[index];
    const bool valid = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
                       character == '_' || character == '-' || character == '.';
    if (!valid)
      return false;
  }
  return true;
}

std::string_view action_family_name(const CompositionAction& action) noexcept
{
  if (std::holds_alternative<SyntheticTraitReplacement>(action) ||
      std::holds_alternative<SyntheticTraitOverlay>(action))
    return kSyntheticTraitFamily;
  if (std::holds_alternative<SyntheticOptionReplacement>(action) ||
      std::holds_alternative<SyntheticOptionOverlay>(action))
    return kSyntheticOptionFamily;
  return {};
}

bool definition_has_reference(const SyntheticDefinition& definition) noexcept
{
  if (const auto* option = std::get_if<SyntheticOptionDefinition>(&definition))
    return option->trait.has_value();
  return false;
}

bool operation_has_reference(const ContentOperation& operation) noexcept
{
  if (const auto* replacement = std::get_if<SyntheticOptionReplacement>(&operation.action))
    return replacement->trait.has_value();
  if (const auto* overlay = std::get_if<SyntheticOptionOverlay>(&operation.action))
    return overlay->set_trait.has_value();
  return false;
}

CompositionHistoryOperation history_operation(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::replace:
      return CompositionHistoryOperation::replace;
    case CompositionOperationKind::overlay:
      return CompositionHistoryOperation::overlay;
    case CompositionOperationKind::disable:
      return CompositionHistoryOperation::disable;
    case CompositionOperationKind::remove:
      return CompositionHistoryOperation::remove;
  }
  return CompositionHistoryOperation::replace;
}

bool package_ordered(const ClosureMap& closures, const PackageId& first, const PackageId& second)
{
  const auto first_iterator = closures.find(first);
  if (first_iterator != closures.end() && first_iterator->second.contains(second))
    return true;
  const auto second_iterator = closures.find(second);
  return second_iterator != closures.end() && second_iterator->second.contains(first);
}

core::Status validate_reference_semantics(const ContentReference& reference, const ContentId& holder,
                                          const ContentPackage& author, bool from_operation, const BaseMap& base_map,
                                          const ClosureMap& closures, const ContentLimits& limits)
{
  const auto subject = [&]() -> std::string
  {
    if (from_operation)
    {
      return "Reference in operation by package '" + author.id.value() + "' (contributor '" +
             author.contributor.value() + "') on '" + holder.canonical() + "'";
    }
    return "Reference from '" + holder.canonical() + "' (package '" + author.id.value() + "', contributor '" +
           author.contributor.value() + "')";
  };

  if (!reference.expected_family.valid() || reference.expected_family.value().size() > limits.max_family_length ||
      !reference.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid expected family or target identity");
  }
  if (reference.expected_family != reference.target.family())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.reference_family_mismatch",
                               subject() + " to '" + reference.target.canonical() + "' expects family '" +
                                 reference.expected_family.value() + "' but the target identity family is '" +
                                 reference.target.family().value() + "'");
  }
  if (reference.expected_family.value() != kSyntheticTraitFamily)
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.reference_family_mismatch",
      subject() + " to '" + reference.target.canonical() + "' uses family '" + reference.expected_family.value() +
        "' but synthetic option trait references require family '" + std::string(kSyntheticTraitFamily) + "'");
  }
  const auto target_iterator = base_map.find(reference.target);
  if (target_iterator == base_map.end())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.reference_unresolved",
                               subject() + " to '" + reference.target.canonical() +
                                 "' cannot be resolved: target is not defined by any selected package");
  }
  const PackageId& owner_id = target_iterator->second.owner->id;
  const auto closure_iterator = closures.find(author.id);
  const bool visible =
    owner_id == author.id || (closure_iterator != closures.end() && closure_iterator->second.contains(owner_id));
  if (!visible)
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.reference_not_visible",
      subject() + " to '" + reference.target.canonical() + "' is not visible: target is owned by package '" +
        owner_id.value() + "' which is not package '" + author.id.value() + "' or one of its declared dependencies");
  }
  return core::Status::ok();
}

} // namespace

core::Status resolve_content(const PackageCatalog& catalog, const ContentProfile& profile,
                             std::shared_ptr<const ResolvedContent>& out, const ResolutionOptions& options)
{
  const ContentLimits& limits = options.limits;
  if (!valid_profile_name(profile.name, limits))
  {
    return core::Status::error(
      core::ErrorCategory::validation, "content.invalid_profile",
      "Invalid resolution profile name '" + diagnostic_excerpt(profile.name) +
        "': expected a lowercase ASCII letter followed by lowercase letters, digits, '_', '-' or '.', within " +
        std::to_string(limits.max_profile_name_length) + " bytes");
  }

  std::vector<PackageId> roots = profile.packages;
  for (const PackageId& root : roots)
  {
    if (!root.valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' contains an invalid package identifier");
    }
  }
  std::sort(roots.begin(), roots.end());
  for (std::size_t index = 1; index < roots.size(); ++index)
  {
    if (roots[index - 1] == roots[index])
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                                 "Profile '" + profile.name + "' lists package '" + roots[index].value() +
                                   "' more than once");
    }
  }

  enum class VisitState : std::uint8_t
  {
    visiting,
    done,
  };

  std::map<PackageId, VisitState> visit_state;
  std::vector<PackageId> stack;
  std::vector<const ContentPackage*> order;
  std::size_t visited_count = 0;

  std::function<core::Status(const PackageId&)> visit = [&](const PackageId& package_id) -> core::Status
  {
    const auto state_iterator = visit_state.find(package_id);
    if (state_iterator != visit_state.end())
    {
      if (state_iterator->second == VisitState::done)
        return core::Status::ok();
      return core::Status::error(core::ErrorCategory::validation, "content.dependency_cycle",
                                 "Dependency cycle detected at package '" + package_id.value() + "'");
    }

    const ContentPackage* package = catalog.find(package_id);
    if (package == nullptr)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                 "Package '" + package_id.value() + "' is not present in the catalog");
    }
    if (visited_count >= limits.max_packages)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                 "Resolution exceeds selected package limit of " + std::to_string(limits.max_packages));
    }
    ++visited_count;
    const core::Status package_validation = validate_package(*package, limits);
    if (!package_validation)
      return package_validation;

    visit_state.emplace(package_id, VisitState::visiting);
    stack.push_back(package_id);

    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    for (const PackageDependency& dependency : dependencies)
    {
      const ContentPackage* target = catalog.find(dependency.id);
      if (target == nullptr)
      {
        if (dependency.optional)
          continue;
        return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                   "Package '" + package->id.value() + "' (contributor '" +
                                     package->contributor.value() + "') requires dependency '" + dependency.id.value() +
                                     "' satisfying '" + dependency.constraint.canonical() +
                                     "' but the catalog has no such package");
      }
      if (!dependency.constraint.matches(target->version))
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.dependency_version_mismatch",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') requires " +
            (dependency.optional ? "optional " : "") + "dependency '" + dependency.id.value() + "' satisfying '" +
            dependency.constraint.canonical() + "' but the available version is '" + target->version.canonical() + "'");
      }
      const auto target_state = visit_state.find(dependency.id);
      if (target_state != visit_state.end() && target_state->second == VisitState::visiting)
      {
        std::string cycle;
        const auto position = std::find(stack.begin(), stack.end(), dependency.id);
        for (auto iterator = position; iterator != stack.end(); ++iterator)
        {
          cycle += iterator->value();
          cycle += " -> ";
        }
        cycle += dependency.id.value();
        return core::Status::error(core::ErrorCategory::validation, "content.dependency_cycle",
                                   "Dependency cycle detected: " + cycle);
      }
      const core::Status dependency_status = visit(dependency.id);
      if (!dependency_status)
        return dependency_status;
    }

    stack.pop_back();
    visit_state[package_id] = VisitState::done;
    order.push_back(package);
    return core::Status::ok();
  };

  for (const PackageId& root : roots)
  {
    if (catalog.find(root) == nullptr)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.missing_dependency",
                                 "Selected package '" + root.value() + "' is not present in the catalog");
    }
    const core::Status root_status = visit(root);
    if (!root_status)
      return root_status;
  }

  std::vector<const ContentPackage*> sorted_packages = order;
  std::sort(sorted_packages.begin(), sorted_packages.end(),
            [](const ContentPackage* first, const ContentPackage* second) { return first->id < second->id; });

  std::map<ContentNamespace, const ContentPackage*> namespace_owners;
  for (const ContentPackage* package : sorted_packages)
  {
    std::vector<ContentNamespace> namespaces = package->owned_namespaces;
    std::sort(namespaces.begin(), namespaces.end());
    for (const ContentNamespace& name_space : namespaces)
    {
      const auto [iterator, inserted] = namespace_owners.emplace(name_space, package);
      if (!inserted)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.namespace_conflict",
                                   "Namespace '" + name_space.value() + "' is owned by both package '" +
                                     iterator->second->id.value() + "' (contributor '" +
                                     iterator->second->contributor.value() + "') and package '" + package->id.value() +
                                     "' (contributor '" + package->contributor.value() + "')");
      }
    }
  }

  std::vector<BaseEntry> base_entries;
  for (const ContentPackage* package : sorted_packages)
    for (const SyntheticDefinition& definition : package->definitions)
      base_entries.push_back(BaseEntry{&definition, package});
  std::sort(base_entries.begin(), base_entries.end(),
            [](const BaseEntry& first, const BaseEntry& second)
            {
              const ContentId& first_id = definition_id(*first.definition);
              const ContentId& second_id = definition_id(*second.definition);
              if (first_id != second_id)
                return first_id < second_id;
              return first.owner->id < second.owner->id;
            });
  if (base_entries.size() > limits.max_total_definitions)
  {
    return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                               "Resolution exceeds total definition limit of " +
                                 std::to_string(limits.max_total_definitions));
  }
  for (std::size_t index = 1; index < base_entries.size(); ++index)
  {
    const ContentId& first_id = definition_id(*base_entries[index - 1].definition);
    const ContentId& second_id = definition_id(*base_entries[index].definition);
    if (first_id == second_id)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.duplicate_definition",
                                 "Content identity '" + second_id.canonical() + "' is defined by both package '" +
                                   base_entries[index - 1].owner->id.value() + "' (contributor '" +
                                   base_entries[index - 1].owner->contributor.value() + "') and package '" +
                                   base_entries[index].owner->id.value() + "' (contributor '" +
                                   base_entries[index].owner->contributor.value() + "')");
    }
  }

  BaseMap base_map;
  for (const BaseEntry& entry : base_entries)
    base_map.emplace(definition_id(*entry.definition), entry);

  std::size_t total_references = 0;
  for (const ContentPackage* package : sorted_packages)
  {
    for (const SyntheticDefinition& definition : package->definitions)
    {
      if (!definition_has_reference(definition))
        continue;
      if (total_references >= limits.max_total_references)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                   "Resolution exceeds content reference limit of " +
                                     std::to_string(limits.max_total_references));
      }
      ++total_references;
    }
    for (const ContentOperation& operation : package->operations)
    {
      if (!operation_has_reference(operation))
        continue;
      if (total_references >= limits.max_total_references)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                   "Resolution exceeds content reference limit of " +
                                     std::to_string(limits.max_total_references));
      }
      ++total_references;
    }
  }

  ClosureMap closures;
  std::function<const std::set<PackageId>&(const PackageId&)> closure_of =
    [&](const PackageId& package_id) -> const std::set<PackageId>&
  {
    const auto existing = closures.find(package_id);
    if (existing != closures.end())
      return existing->second;
    auto [iterator, inserted] = closures.emplace(package_id, std::set<PackageId>{});
    (void)inserted;
    const ContentPackage* package = catalog.find(package_id);
    if (package == nullptr)
      return iterator->second;
    for (const PackageDependency& dependency : package->dependencies)
    {
      if (catalog.find(dependency.id) == nullptr)
        continue;
      iterator->second.insert(dependency.id);
      const std::set<PackageId>& transitive = closure_of(dependency.id);
      iterator->second.insert(transitive.begin(), transitive.end());
    }
    return iterator->second;
  };
  for (const ContentPackage* package : order)
    static_cast<void>(closure_of(package->id));

  for (const BaseEntry& entry : base_entries)
  {
    const ContentId& id = definition_id(*entry.definition);
    if (const auto* option = std::get_if<SyntheticOptionDefinition>(entry.definition))
    {
      if (option->trait.has_value())
      {
        const core::Status reference_status =
          validate_reference_semantics(*option->trait, id, *entry.owner, false, base_map, closures, limits);
        if (!reference_status)
          return reference_status;
      }
    }
  }

  std::map<ContentId, std::vector<Modifier>> modifiers;
  for (const ContentPackage* package : order)
  {
    std::vector<const ContentOperation*> operations;
    operations.reserve(package->operations.size());
    for (const ContentOperation& operation : package->operations)
      operations.push_back(&operation);
    std::sort(operations.begin(), operations.end(), [](const ContentOperation* first, const ContentOperation* second)
              { return first->target < second->target; });
    for (const ContentOperation* operation : operations)
    {
      if (!operation->target.valid())
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                                   "Package '" + package->id.value() +
                                     "' declares an operation with an invalid target identity");
      }
      const auto target_iterator = base_map.find(operation->target);
      if (target_iterator == base_map.end())
      {
        return core::Status::error(core::ErrorCategory::validation, "content.operation_target_missing",
                                   "Package '" + package->id.value() + "' (contributor '" +
                                     package->contributor.value() + "') operation '" +
                                     to_string(operation_kind(operation->action)) +
                                     "' targets unknown content identity '" + operation->target.canonical() + "'");
      }
      const BaseEntry& target = target_iterator->second;
      if (target.owner->id == package->id)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.composition_conflict",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() +
            "') cannot apply operation '" + to_string(operation_kind(operation->action)) + "' to its own definition '" +
            operation->target.canonical() + "'; composition must target a visible dependency definition");
      }
      const std::set<PackageId>& closure = closure_of(package->id);
      if (!closure.contains(target.owner->id))
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_not_visible",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') operation '" +
            to_string(operation_kind(operation->action)) + "' targets '" + operation->target.canonical() +
            "' owned by package '" + target.owner->id.value() + "' which is not visible through declared dependencies");
      }
      const std::string_view expected_family = action_family_name(operation->action);
      const std::string_view target_family = synthetic_family_name(*target.definition);
      if (!expected_family.empty() && expected_family != target_family)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_family_mismatch",
          "Package '" + package->id.value() + "' operation '" + to_string(operation_kind(operation->action)) +
            "' on '" + operation->target.canonical() + "' supplies family '" + std::string(expected_family) +
            "' but the target definition family is '" + std::string(target_family) + "'");
      }
      if (const auto* replacement = std::get_if<SyntheticOptionReplacement>(&operation->action))
      {
        if (replacement->trait.has_value())
        {
          const core::Status reference_status = validate_reference_semantics(
            *replacement->trait, operation->target, *package, true, base_map, closures, limits);
          if (!reference_status)
            return reference_status;
        }
      }
      if (const auto* overlay = std::get_if<SyntheticOptionOverlay>(&operation->action))
      {
        if (overlay->set_trait.has_value())
        {
          const core::Status reference_status = validate_reference_semantics(
            *overlay->set_trait, operation->target, *package, true, base_map, closures, limits);
          if (!reference_status)
            return reference_status;
        }
      }
      modifiers[operation->target].push_back(Modifier{package, operation});
    }
  }

  for (const auto& [target, entries] : modifiers)
  {
    for (std::size_t first = 0; first < entries.size(); ++first)
    {
      for (std::size_t second = first + 1u; second < entries.size(); ++second)
      {
        if (package_ordered(closures, entries[first].package->id, entries[second].package->id))
          continue;
        return core::Status::error(
          core::ErrorCategory::validation, "content.composition_conflict",
          "Composition conflict on '" + target.canonical() + "': package '" + entries[first].package->id.value() +
            "' (contributor '" + entries[first].package->contributor.value() + "', operation '" +
            to_string(operation_kind(entries[first].operation->action)) + "') and package '" +
            entries[second].package->id.value() + "' (contributor '" + entries[second].package->contributor.value() +
            "', operation '" + to_string(operation_kind(entries[second].operation->action)) +
            "') are not ordered by a dependency relationship");
      }
    }
  }

  std::map<ContentId, WorkingRecord> working;
  for (const BaseEntry& entry : base_entries)
  {
    if (limits.max_history_entries_per_definition == 0u)
    {
      return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                 "Composition history for '" + definition_id(*entry.definition).canonical() +
                                   "' exceeds the configured limit of 0 entries; the base add requires one entry");
    }
    WorkingRecord record;
    record.definition = *entry.definition;
    record.status = DefinitionStatus::resolved;
    record.history.push_back(CompositionHistoryEntry{entry.owner->contributor, entry.owner->id, entry.owner->version,
                                                     CompositionHistoryOperation::add});
    working.emplace(definition_id(*entry.definition), std::move(record));
  }

  for (const ContentPackage* package : order)
  {
    std::vector<const ContentOperation*> operations;
    operations.reserve(package->operations.size());
    for (const ContentOperation& operation : package->operations)
      operations.push_back(&operation);
    std::sort(operations.begin(), operations.end(), [](const ContentOperation* first, const ContentOperation* second)
              { return first->target < second->target; });
    for (const ContentOperation* operation : operations)
    {
      WorkingRecord& record = working.find(operation->target)->second;
      if (record.status != DefinitionStatus::resolved)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_target_unavailable",
          "Package '" + package->id.value() + "' (contributor '" + package->contributor.value() + "') operation '" +
            to_string(operation_kind(operation->action)) + "' cannot target '" + operation->target.canonical() +
            "' because the target is already " + to_string(record.status) + " by composition history");
      }
      if (record.history.size() >= limits.max_history_entries_per_definition)
      {
        return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                                   "Composition history for '" + operation->target.canonical() +
                                     "' exceeds the configured limit of " +
                                     std::to_string(limits.max_history_entries_per_definition) + " entries");
      }

      bool compatible = true;
      if (const auto* trait_replacement = std::get_if<SyntheticTraitReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = trait_replacement->label;
          current->magnitude = trait_replacement->magnitude;
        }
      }
      else if (const auto* option_replacement = std::get_if<SyntheticOptionReplacement>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          current->label = option_replacement->label;
          current->value = option_replacement->value;
          current->trait = option_replacement->trait;
        }
      }
      else if (const auto* trait_overlay = std::get_if<SyntheticTraitOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticTraitDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (trait_overlay->label.has_value())
            current->label = *trait_overlay->label;
          if (trait_overlay->magnitude.has_value())
            current->magnitude = *trait_overlay->magnitude;
        }
      }
      else if (const auto* option_overlay = std::get_if<SyntheticOptionOverlay>(&operation->action))
      {
        auto* current = std::get_if<SyntheticOptionDefinition>(&record.definition);
        if (current == nullptr)
          compatible = false;
        else
        {
          if (option_overlay->label.has_value())
            current->label = *option_overlay->label;
          if (option_overlay->value.has_value())
            current->value = *option_overlay->value;
          if (option_overlay->clear_trait)
            current->trait.reset();
          else if (option_overlay->set_trait.has_value())
            current->trait = option_overlay->set_trait;
        }
      }
      else if (std::holds_alternative<DisableOperation>(operation->action))
      {
        record.status = DefinitionStatus::disabled;
      }
      else
      {
        record.status = DefinitionStatus::removed;
      }
      if (!compatible)
      {
        return core::Status::error(
          core::ErrorCategory::validation, "content.operation_family_mismatch",
          "Package '" + package->id.value() + "' operation '" + to_string(operation_kind(operation->action)) +
            "' on '" + operation->target.canonical() + "' does not match the current definition family '" +
            std::string(synthetic_family_name(record.definition)) + "'");
      }
      record.history.push_back(CompositionHistoryEntry{package->contributor, package->id, package->version,
                                                       history_operation(operation_kind(operation->action))});
    }
  }

  for (const auto& [id, record] : working)
  {
    if (record.status != DefinitionStatus::resolved)
      continue;
    const auto* option = std::get_if<SyntheticOptionDefinition>(&record.definition);
    if (option == nullptr || !option->trait.has_value())
      continue;
    const auto target_iterator = working.find(option->trait->target);
    if (target_iterator == working.end())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.reference_unresolved",
                                 "Resolved definition '" + id.canonical() + "' references '" +
                                   option->trait->target.canonical() + "' which is not defined");
    }
    if (target_iterator->second.status == DefinitionStatus::disabled)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.reference_disabled",
                                 "Resolved definition '" + id.canonical() + "' references '" +
                                   option->trait->target.canonical() + "' which was disabled by composition");
    }
    if (target_iterator->second.status == DefinitionStatus::removed)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.reference_removed",
                                 "Resolved definition '" + id.canonical() + "' references '" +
                                   option->trait->target.canonical() + "' which was removed by composition");
    }
  }

  std::vector<ResolvedPackageRecord> package_records;
  package_records.reserve(order.size());
  for (const ContentPackage* package : order)
  {
    ResolvedPackageRecord record;
    record.id = package->id;
    record.version = package->version;
    record.contributor = package->contributor;
    record.owned_namespaces = package->owned_namespaces;
    std::sort(record.owned_namespaces.begin(), record.owned_namespaces.end());
    std::vector<PackageDependency> dependencies = package->dependencies;
    std::sort(dependencies.begin(), dependencies.end(),
              [](const PackageDependency& first, const PackageDependency& second) { return first.id < second.id; });
    record.dependencies.reserve(dependencies.size());
    for (const PackageDependency& dependency : dependencies)
    {
      record.dependencies.push_back(ResolvedDependencyRecord{dependency.id, dependency.constraint, dependency.optional,
                                                             catalog.find(dependency.id) != nullptr});
    }
    record.source_origin = package->source_origin;
    package_records.push_back(std::move(record));
  }

  std::vector<ResolvedDefinition> resolved_definitions;
  std::vector<DefinitionProvenance> provenance_records;
  resolved_definitions.reserve(working.size());
  provenance_records.reserve(working.size());
  for (const auto& [id, record] : working)
  {
    provenance_records.push_back(DefinitionProvenance{id, record.status, record.history});
    if (record.status == DefinitionStatus::resolved)
      resolved_definitions.push_back(ResolvedDefinition{record.definition, record.history});
  }

  std::string semantic_text;
  semantic_text += "ct-content-semantic-v1\n";
  semantic_text += "definitions=" + std::to_string(resolved_definitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolved_definitions)
    append_definition_line(semantic_text, definition.definition);

  std::string provenance_text;
  provenance_text += "ct-content-trace-v1\n";
  provenance_text += "profile=";
  append_canonical_text(provenance_text, profile.name);
  provenance_text += "\n";
  provenance_text += "packages=" + std::to_string(package_records.size()) + "\n";
  for (const ResolvedPackageRecord& package : package_records)
  {
    provenance_text += "package id=";
    append_canonical_text(provenance_text, package.id.value());
    provenance_text += " version=";
    append_canonical_text(provenance_text, package.version.canonical());
    provenance_text += " contributor=";
    append_canonical_text(provenance_text, package.contributor.value());
    provenance_text += " namespaces=";
    for (std::size_t index = 0; index < package.owned_namespaces.size(); ++index)
    {
      if (index != 0u)
        provenance_text += ',';
      append_canonical_text(provenance_text, package.owned_namespaces[index].value());
    }
    provenance_text += " origin=";
    if (package.source_origin.has_value())
    {
      append_canonical_text(provenance_text, package.source_origin->kind);
      provenance_text += ':';
      append_canonical_text(provenance_text, package.source_origin->locator);
    }
    else
    {
      provenance_text += "none";
    }
    provenance_text += "\n";
    for (const ResolvedDependencyRecord& dependency : package.dependencies)
    {
      provenance_text += "dependency package=";
      append_canonical_text(provenance_text, package.id.value());
      provenance_text += " target=";
      append_canonical_text(provenance_text, dependency.id.value());
      provenance_text += " constraint=";
      append_canonical_text(provenance_text, dependency.constraint.canonical());
      provenance_text += " optional=";
      provenance_text += dependency.optional ? "1" : "0";
      provenance_text += " selected=";
      provenance_text += dependency.selected ? "1" : "0";
      provenance_text += "\n";
    }
  }
  provenance_text += "definitions=" + std::to_string(resolved_definitions.size()) + "\n";
  for (const ResolvedDefinition& definition : resolved_definitions)
    append_definition_line(provenance_text, definition.definition);
  provenance_text += "composition=" + std::to_string(provenance_records.size()) + "\n";
  for (const DefinitionProvenance& record : provenance_records)
  {
    provenance_text += "composition id=";
    append_canonical_text(provenance_text, record.id.canonical());
    provenance_text += " status=";
    provenance_text += to_string(record.status);
    provenance_text += "\n";
    for (std::size_t index = 0; index < record.history.size(); ++index)
    {
      const CompositionHistoryEntry& entry = record.history[index];
      provenance_text += "history id=";
      append_canonical_text(provenance_text, record.id.canonical());
      provenance_text += " index=" + std::to_string(index);
      provenance_text += " contributor=";
      append_canonical_text(provenance_text, entry.contributor.value());
      provenance_text += " package=";
      append_canonical_text(provenance_text, entry.package.value());
      provenance_text += " version=";
      append_canonical_text(provenance_text, entry.version.canonical());
      provenance_text += " operation=";
      provenance_text += to_string(entry.operation);
      provenance_text += "\n";
    }
  }

  auto result = std::shared_ptr<const ResolvedContent>(
    new ResolvedContent(profile.name, std::move(package_records), std::move(resolved_definitions),
                        std::move(provenance_records), std::move(semantic_text), std::move(provenance_text)));
  out = std::move(result);
  return core::Status::ok();
}

} // namespace ct::content
