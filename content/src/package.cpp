#include <ct/content/package.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::content
{

namespace
{

core::Status contextualize(const core::Status& status, std::string_view context)
{
  if (status)
    return status;
  const core::Diagnostic& diagnostic = status.diagnostics().front();
  return core::Status::error(diagnostic.category, diagnostic.code, std::string(context) + diagnostic.message);
}

core::Status limit_exceeded(std::string_view package_id, std::string_view limit_name, std::size_t count,
                            std::size_t limit)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                             "Package '" + std::string(package_id) + "' exceeds " + std::string(limit_name) + ": " +
                               std::to_string(count) + " declared, limit " + std::to_string(limit));
}

bool owns_namespace(const ContentPackage& package, const ContentNamespace& name_space) noexcept
{
  return std::find(package.owned_namespaces.begin(), package.owned_namespaces.end(), name_space) !=
         package.owned_namespaces.end();
}

} // namespace

core::Status validate_package(const ContentPackage& package, const ContentLimits& limits)
{
  if (!package.id.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_package_id",
                               "Package manifest has an invalid or missing identifier");
  }
  const std::string_view package_id = package.id.value();
  if (!package.version.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_version",
                               "Package '" + std::string(package_id) + "' has an invalid or missing version");
  }
  if (!package.contributor.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_contributor",
                               "Package '" + std::string(package_id) + "' has an invalid or missing contributor");
  }
  if (package.source_origin.has_value())
  {
    const core::Status origin_status = validate_source_origin(*package.source_origin, limits);
    if (!origin_status)
    {
      const core::Diagnostic& diagnostic = origin_status.diagnostics().front();
      return core::Status::error(diagnostic.category, diagnostic.code,
                                 "Package '" + std::string(package_id) + "': " + diagnostic.message);
    }
  }

  if (package.owned_namespaces.size() > limits.max_namespaces_per_package)
  {
    return limit_exceeded(package_id, "owned namespace limit", package.owned_namespaces.size(),
                          limits.max_namespaces_per_package);
  }
  if (package.dependencies.size() > limits.max_dependencies_per_package)
  {
    return limit_exceeded(package_id, "dependency limit", package.dependencies.size(),
                          limits.max_dependencies_per_package);
  }
  if (package.definitions.size() > limits.max_definitions_per_package)
  {
    return limit_exceeded(package_id, "definition limit", package.definitions.size(),
                          limits.max_definitions_per_package);
  }
  if (package.operations.size() > limits.max_operations_per_package)
    return limit_exceeded(package_id, "operation limit", package.operations.size(), limits.max_operations_per_package);

  for (std::size_t index = 0; index < package.owned_namespaces.size(); ++index)
  {
    const ContentNamespace& name_space = package.owned_namespaces[index];
    if (!name_space.valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_namespace",
                                 "Package '" + std::string(package_id) + "' declares an invalid owned namespace");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.owned_namespaces[prior] == name_space)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_namespace",
                                   "Package '" + std::string(package_id) + "' declares owned namespace '" +
                                     name_space.value() + "' more than once");
      }
    }
  }

  for (std::size_t index = 0; index < package.dependencies.size(); ++index)
  {
    const PackageDependency& dependency = package.dependencies[index];
    if (!dependency.id.valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_package_id",
                                 "Package '" + std::string(package_id) +
                                   "' declares a dependency with an invalid package identifier");
    }
    if (dependency.constraint.op != VersionOperator::any && !dependency.constraint.version.valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_version_constraint",
                                 "Package '" + std::string(package_id) + "' dependency '" + dependency.id.value() +
                                   "' has an invalid version bound");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.dependencies[prior].id == dependency.id)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_dependency",
                                   "Package '" + std::string(package_id) + "' declares duplicate dependency '" +
                                     dependency.id.value() + "'");
      }
    }
  }

  for (std::size_t index = 0; index < package.definitions.size(); ++index)
  {
    const SyntheticDefinition& definition = package.definitions[index];
    const core::Status definition_status = validate_new_definition(definition, limits);
    if (!definition_status)
      return contextualize(definition_status, "Package '" + std::string(package_id) + "': ");
    const ContentId& id = definition_id(definition);
    if (!owns_namespace(package, id.namespace_name()))
    {
      return core::Status::error(core::ErrorCategory::validation, "content.identity_not_owned",
                                 "Definition '" + id.canonical() + "' uses namespace '" + id.namespace_name().value() +
                                   "' that is not owned by package '" + std::string(package_id) + "' (contributor '" +
                                   package.contributor.value() + "')");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (definition_id(package.definitions[prior]) == id)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_definition",
                                   "Package '" + std::string(package_id) + "' defines content identity '" +
                                     id.canonical() + "' more than once");
      }
    }
  }

  for (std::size_t index = 0; index < package.operations.size(); ++index)
  {
    const ContentOperation& operation = package.operations[index];
    const core::Status operation_status = validate_operation_shape(operation, limits);
    if (!operation_status)
      return contextualize(operation_status, "Package '" + std::string(package_id) + "': ");
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.operations[prior].target == operation.target)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_operation",
                                   "Package '" + std::string(package_id) +
                                     "' declares multiple composition operations targeting '" +
                                     operation.target.canonical() + "'");
      }
    }
  }

  return core::Status::ok();
}

PackageCatalog::PackageCatalog(ContentLimits limits) : limits_(std::move(limits)) {}

core::Status PackageCatalog::add(ContentPackage package)
{
  const core::Status validation = validate_package(package, limits_);
  if (!validation)
    return validation;

  const auto iterator =
    std::lower_bound(packages_.begin(), packages_.end(), package.id,
                     [](const ContentPackage& existing, const PackageId& id) { return existing.id < id; });
  if (iterator != packages_.end() && iterator->id == package.id)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.duplicate_package",
                               "Package '" + package.id.value() + "' is already present in the catalog");
  }
  packages_.insert(iterator, std::move(package));
  return core::Status::ok();
}

const ContentPackage* PackageCatalog::find(const PackageId& id) const noexcept
{
  if (!id.valid())
    return nullptr;
  const auto iterator =
    std::lower_bound(packages_.begin(), packages_.end(), id,
                     [](const ContentPackage& existing, const PackageId& target) { return existing.id < target; });
  if (iterator == packages_.end() || iterator->id != id)
    return nullptr;
  return &(*iterator);
}

} // namespace ct::content
