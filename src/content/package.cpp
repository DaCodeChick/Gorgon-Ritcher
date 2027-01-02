#include <ct/content/package.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Content
{

namespace
{

Core::Status Contextualize(const Core::Status& status, std::string_view context)
{
  if (status)
    return status;
  const Core::Diagnostic& diagnostic = status.Diagnostics().front();
  return Core::Status::Error(diagnostic.category, diagnostic.code, std::string(context) + diagnostic.message);
}

Core::Status LimitExceeded(std::string_view packageID, std::string_view limitName, std::size_t count, std::size_t limit)
{
  return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                             "Package '" + std::string(packageID) + "' exceeds " + std::string(limitName) + ": " +
                               std::to_string(count) + " declared, limit " + std::to_string(limit));
}

bool OwnsNamespace(const ContentPackage& package, const ContentNamespace& nameSpace) noexcept
{
  return std::find(package.ownedNamespaces.begin(), package.ownedNamespaces.end(), nameSpace) !=
         package.ownedNamespaces.end();
}

} // namespace

Core::Status ValidatePackage(const ContentPackage& package, const ContentLimits& limits)
{
  if (!package.id.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_package_id",
                               "Package manifest has an invalid or missing identifier");
  }
  const std::string_view packageID = package.id.Value();
  if (!package.version.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_version",
                               "Package '" + std::string(packageID) + "' has an invalid or missing version");
  }
  if (!package.contributor.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_contributor",
                               "Package '" + std::string(packageID) + "' has an invalid or missing contributor");
  }
  if (package.sourceOrigin.has_value())
  {
    const Core::Status originStatus = ValidateSourceOrigin(*package.sourceOrigin, limits);
    if (!originStatus)
    {
      const Core::Diagnostic& diagnostic = originStatus.Diagnostics().front();
      return Core::Status::Error(diagnostic.category, diagnostic.code,
                                 "Package '" + std::string(packageID) + "': " + diagnostic.message);
    }
  }

  if (package.ownedNamespaces.size() > limits.maxNamespacesPerPackage)
  {
    return LimitExceeded(packageID, "owned namespace limit", package.ownedNamespaces.size(),
                         limits.maxNamespacesPerPackage);
  }
  if (package.dependencies.size() > limits.maxDependenciesPerPackage)
    return LimitExceeded(packageID, "dependency limit", package.dependencies.size(), limits.maxDependenciesPerPackage);
  if (package.definitions.size() > limits.maxDefinitionsPerPackage)
    return LimitExceeded(packageID, "definition limit", package.definitions.size(), limits.maxDefinitionsPerPackage);
  if (package.operations.size() > limits.maxOperationsPerPackage)
    return LimitExceeded(packageID, "operation limit", package.operations.size(), limits.maxOperationsPerPackage);

  for (std::size_t index = 0; index < package.ownedNamespaces.size(); ++index)
  {
    const ContentNamespace& nameSpace = package.ownedNamespaces[index];
    if (!nameSpace.Valid())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_namespace",
                                 "Package '" + std::string(packageID) + "' declares an invalid owned namespace");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.ownedNamespaces[prior] == nameSpace)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_namespace",
                                   "Package '" + std::string(packageID) + "' declares owned namespace '" +
                                     nameSpace.Value() + "' more than once");
      }
    }
  }

  for (std::size_t index = 0; index < package.dependencies.size(); ++index)
  {
    const PackageDependency& dependency = package.dependencies[index];
    if (!dependency.id.Valid())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_package_id",
                                 "Package '" + std::string(packageID) +
                                   "' declares a dependency with an invalid package identifier");
    }
    if (dependency.constraint.op != VersionOperator::Any && !dependency.constraint.version.Valid())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_version_constraint",
                                 "Package '" + std::string(packageID) + "' dependency '" + dependency.id.Value() +
                                   "' has an invalid version bound");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.dependencies[prior].id == dependency.id)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_dependency",
                                   "Package '" + std::string(packageID) + "' declares duplicate dependency '" +
                                     dependency.id.Value() + "'");
      }
    }
  }

  for (std::size_t index = 0; index < package.definitions.size(); ++index)
  {
    const ContentDefinition& definition = package.definitions[index];
    const Core::Status definitionStatus = ValidateNewDefinition(definition, limits);
    if (!definitionStatus)
      return Contextualize(definitionStatus, "Package '" + std::string(packageID) + "': ");
    const ContentID& id = DefinitionID(definition);
    if (!OwnsNamespace(package, id.NamespaceName()))
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.identity_not_owned",
                                 "Definition '" + id.Canonical() + "' uses namespace '" + id.NamespaceName().Value() +
                                   "' that is not owned by package '" + std::string(packageID) + "' (contributor '" +
                                   package.contributor.Value() + "')");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (DefinitionID(package.definitions[prior]) == id)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_definition",
                                   "Package '" + std::string(packageID) + "' defines content identity '" +
                                     id.Canonical() + "' more than once");
      }
    }
  }

  for (std::size_t index = 0; index < package.operations.size(); ++index)
  {
    const ContentOperation& operation = package.operations[index];
    const Core::Status operationStatus = ValidateOperationShape(operation, limits);
    if (!operationStatus)
      return Contextualize(operationStatus, "Package '" + std::string(packageID) + "': ");
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (package.operations[prior].target == operation.target)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_operation",
                                   "Package '" + std::string(packageID) +
                                     "' declares multiple composition operations targeting '" +
                                     operation.target.Canonical() + "'");
      }
    }
  }

  return Core::Status::Ok();
}

PackageCatalog::PackageCatalog(ContentLimits limits) : limits_(std::move(limits)) {}

Core::Status PackageCatalog::Add(ContentPackage package)
{
  const Core::Status validation = ValidatePackage(package, limits_);
  if (!validation)
    return validation;

  const auto iterator =
    std::lower_bound(packages_.begin(), packages_.end(), package.id,
                     [](const ContentPackage& existing, const PackageID& id) { return existing.id < id; });
  if (iterator != packages_.end() && iterator->id == package.id)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_package",
                               "Package '" + package.id.Value() + "' is already present in the catalog");
  }
  packages_.insert(iterator, std::move(package));
  return Core::Status::Ok();
}

const ContentPackage* PackageCatalog::Find(const PackageID& id) const noexcept
{
  if (!id.Valid())
    return nullptr;
  const auto iterator =
    std::lower_bound(packages_.begin(), packages_.end(), id,
                     [](const ContentPackage& existing, const PackageID& target) { return existing.id < target; });
  if (iterator == packages_.end() || iterator->id != id)
    return nullptr;
  return &(*iterator);
}

} // namespace CT::Content
