#include "content_text.hpp"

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

Core::Status PersistenceError(std::string_view packageID, std::string code, std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, std::move(code),
                             "Package '" + std::string(packageID) + "' persistence metadata: " + std::move(message));
}

bool ValidPersistenceFieldName(std::string_view name) noexcept
{
  return name.size() <= PersistenceFieldNameLength && ValidLowerToken(name, false);
}

Core::Status ValidatePersistenceField(const std::string& packageID, const PersistenceFieldDefinition& field)
{
  if (!ValidPersistenceFieldName(field.name))
    return PersistenceError(packageID, "content.invalid_persistence_schema",
                            "invalid field name '" + DiagnosticExcerpt(field.name) + "'");
  switch (field.type)
  {
    case PersistenceFieldType::Integer:
      if (field.minimum > field.maximum || field.maxBytes != 0u || field.referenceFamily.Valid())
        return PersistenceError(packageID, "content.invalid_persistence_schema",
                                "integer field '" + field.name + "' has invalid bounds or unexpected attributes");
      return Core::Status::Ok();
    case PersistenceFieldType::Boolean:
      if (field.minimum != 0 || field.maximum != 0 || field.maxBytes != 0u || field.referenceFamily.Valid())
        return PersistenceError(packageID, "content.invalid_persistence_schema",
                                "boolean field '" + field.name + "' has unexpected attributes");
      return Core::Status::Ok();
    case PersistenceFieldType::Text:
      if (field.minimum != 0 || field.maximum != 0 || field.maxBytes == 0u ||
          field.maxBytes > MaxPersistenceTextBytes || field.referenceFamily.Valid())
        return PersistenceError(packageID, "content.invalid_persistence_schema",
                                "text field '" + field.name + "' has invalid maximum byte length");
      return Core::Status::Ok();
    case PersistenceFieldType::Reference:
      if (field.minimum != 0 || field.maximum != 0 || field.maxBytes != 0u || !field.referenceFamily.Valid())
        return PersistenceError(packageID, "content.invalid_persistence_schema",
                                "reference field '" + field.name + "' requires an expected content family");
      return Core::Status::Ok();
  }
  return PersistenceError(packageID, "content.invalid_persistence_schema", "unknown persistence field type");
}

Core::Status ValidatePersistenceMetadata(const ContentPackage& package, const ContentLimits& limits)
{
  const std::string& packageID = package.id.Value();
  if (package.persistenceProfile.has_value())
  {
    const PersistenceProfileDefinition& profile = *package.persistenceProfile;
    if (!ValidProfileName(profile.name, limits) || profile.version == 0u)
      return PersistenceError(packageID, "content.invalid_persistence_profile",
                              "persistence_profile requires a valid profile name and positive version");
  }
  if (package.persistenceSchemas.size() > limits.maxPersistenceSchemasPerPackage)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                               "Package '" + packageID + "' exceeds persistence schema limit");
  if (package.persistenceMigrations.size() > limits.maxPersistenceMigrationsPerPackage)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                               "Package '" + packageID + "' exceeds persistence migration limit");
  if (package.persistenceReplacements.size() > limits.maxPersistenceReplacementsPerPackage)
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                               "Package '" + packageID + "' exceeds persistence replacement limit");

  for (std::size_t index = 0; index < package.persistenceReplacements.size(); ++index)
  {
    const PersistenceReplacementDefinition& replacement = package.persistenceReplacements[index];
    if (!replacement.replacedPackage.Valid() || !replacement.replacedVersion.Valid() ||
        !replacement.sourceNamespace.Valid() || !replacement.targetNamespace.Valid() ||
        !OwnsNamespace(package, replacement.targetNamespace))
      return PersistenceError(packageID, "content.persistence_ownership",
                              "replacement declaration has invalid identity or unowned target namespace");
    for (std::size_t prior = 0; prior < index; ++prior)
      if (package.persistenceReplacements[prior].replacedPackage == replacement.replacedPackage)
        return PersistenceError(packageID, "content.invalid_persistence_migration",
                                "duplicate replacement declaration for package '" +
                                  replacement.replacedPackage.Value() + "'");
  }

  for (std::size_t index = 0; index < package.persistenceSchemas.size(); ++index)
  {
    const PersistenceSchemaDefinition& schema = package.persistenceSchemas[index];
    if (!schema.nameSpace.Valid() || schema.version == 0u || !OwnsNamespace(package, schema.nameSpace))
      return PersistenceError(packageID, "content.persistence_ownership",
                              "schema namespace is invalid, unowned or has version zero");
    if (schema.fields.size() > limits.maxPersistenceSchemaFields)
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                 "Package '" + packageID + "' persistence schema exceeds field limit");
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      const PersistenceSchemaDefinition& other = package.persistenceSchemas[prior];
      if (other.nameSpace == schema.nameSpace && other.version == schema.version)
        return PersistenceError(packageID, "content.duplicate_persistence_schema",
                                "duplicate schema '" + schema.nameSpace.Value() + "' version " +
                                  std::to_string(schema.version));
    }
    for (std::size_t fieldIndex = 0; fieldIndex < schema.fields.size(); ++fieldIndex)
    {
      if (Core::Status status = ValidatePersistenceField(packageID, schema.fields[fieldIndex]); !status)
        return status;
      for (std::size_t prior = 0; prior < fieldIndex; ++prior)
        if (schema.fields[prior].name == schema.fields[fieldIndex].name)
          return PersistenceError(packageID, "content.invalid_persistence_schema",
                                  "duplicate field '" + schema.fields[fieldIndex].name + "'");
    }
  }

  auto replacementAuthorizes = [&package](const ContentNamespace& source, const ContentNamespace& target) noexcept
  {
    return std::any_of(package.persistenceReplacements.begin(), package.persistenceReplacements.end(),
                       [&source, &target](const PersistenceReplacementDefinition& replacement)
                       { return replacement.sourceNamespace == source && replacement.targetNamespace == target; });
  };

  for (std::size_t index = 0; index < package.persistenceMigrations.size(); ++index)
  {
    const PersistenceMigrationDefinition& migration = package.persistenceMigrations[index];
    if (!migration.sourceNamespace.Valid() || !migration.targetNamespace.Valid() || migration.sourceVersion == 0u ||
        migration.targetVersion == 0u || !OwnsNamespace(package, migration.targetNamespace))
      return PersistenceError(packageID, "content.persistence_ownership",
                              "migration namespace/version is invalid or target namespace is unowned");
    const bool ownsSource = OwnsNamespace(package, migration.sourceNamespace);
    if (!ownsSource && !replacementAuthorizes(migration.sourceNamespace, migration.targetNamespace))
      return PersistenceError(packageID, "content.persistence_ownership",
                              "migration source namespace '" + migration.sourceNamespace.Value() +
                                "' is outside declared package ownership and replacement authorization");
    if (migration.operations.size() > limits.maxPersistenceMigrationOperations)
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                                 "Package '" + packageID + "' persistence migration exceeds operation limit");
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      const PersistenceMigrationDefinition& other = package.persistenceMigrations[prior];
      if (other.sourceNamespace == migration.sourceNamespace && other.sourceVersion == migration.sourceVersion &&
          other.targetNamespace == migration.targetNamespace && other.targetVersion == migration.targetVersion)
        return PersistenceError(packageID, "content.duplicate_migration",
                                "duplicate migration for '" + migration.sourceNamespace.Value() + "'");
    }
    for (const PersistenceMigrationOperation& operation : migration.operations)
    {
      if (!ValidPersistenceFieldName(operation.field))
        return PersistenceError(packageID, "content.invalid_persistence_migration",
                                "migration uses an invalid field name");
      switch (operation.kind)
      {
        case PersistenceMigrationOperationKind::RenameField:
          if (!ValidPersistenceFieldName(operation.targetField) || operation.targetField == operation.field)
            return PersistenceError(packageID, "content.invalid_persistence_migration",
                                    "rename migration requires distinct valid field names");
          break;
        case PersistenceMigrationOperationKind::RemoveField:
          break;
        case PersistenceMigrationOperationKind::AddIntegerField:
          if (operation.minimum > operation.maximum)
            return PersistenceError(packageID, "content.invalid_persistence_migration",
                                    "add-integer migration has an inverted range");
          break;
        case PersistenceMigrationOperationKind::AddBooleanField:
          break;
        case PersistenceMigrationOperationKind::AddTextField:
          if (operation.maxBytes == 0u || operation.maxBytes > MaxPersistenceTextBytes ||
              operation.text.size() > operation.maxBytes)
            return PersistenceError(packageID, "content.invalid_persistence_migration",
                                    "add-text migration has invalid maximum length or default text");
          break;
        case PersistenceMigrationOperationKind::TransformAdd:
        case PersistenceMigrationOperationKind::TransformSet:
          break;
        case PersistenceMigrationOperationKind::TransformClamp:
          if (operation.minimum > operation.maximum)
            return PersistenceError(packageID, "content.invalid_persistence_migration",
                                    "clamp migration has an inverted range");
          break;
        case PersistenceMigrationOperationKind::RemapReference:
          if (!operation.oldReference.Valid() || !operation.newReference.Valid())
            return PersistenceError(packageID, "content.invalid_persistence_migration",
                                    "remap migration requires valid source and target content identities");
          break;
      }
    }
  }
  return Core::Status::Ok();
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

  if (Core::Status persistenceStatus = ValidatePersistenceMetadata(package, limits); !persistenceStatus)
    return persistenceStatus;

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
