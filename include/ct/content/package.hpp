#pragma once

#include <ct/content/composition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/persistence_definition.hpp>
#include <ct/core/status.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

/// @brief Logical package manifests, catalog and resolution profile inputs.
namespace CT::Content
{

/// @brief Required or optional dependency declaration with one version constraint.
struct PackageDependency final
{
  /// Dependency package identity.
  PackageID id{};
  /// Version constraint the available dependency version must satisfy.
  VersionConstraint constraint{};
  /// When true, an absent dependency package is skipped; a present but incompatible
  /// version is still rejected explicitly rather than silently skipped.
  bool optional{false};

  friend bool operator==(const PackageDependency&, const PackageDependency&) = default;
};

/// @brief Describes a content package, its dependencies, definitions, composition
/// operations and contributor attribution independently of its storage or distribution
/// format.
///
/// A package declares one identity/version/contributor, owned namespaces, dependencies,
/// typed synthetic definitions and explicit composition operations. The manifest is an
/// in-memory validated logical model; this interface operates on in-memory package
/// definitions and does not parse archive, filesystem or network formats. Vector
/// declaration order is not semantic: resolution canonicalizes namespaces, dependencies,
/// definitions and operations before producing traces or diagnostics.
struct ContentPackage final
{
  /// Package identity; unique in a `PackageCatalog`.
  PackageID id{};
  /// Package version.
  PackageVersion version{};
  /// Contributor attribution for the package and its definitions/operations.
  ContributorID contributor{};
  /// Namespaces exclusively owned by this package.
  std::vector<ContentNamespace> ownedNamespaces{};
  /// Declared required/optional dependencies.
  std::vector<PackageDependency> dependencies{};
  /// Base definitions added by this package.
  std::vector<ContentDefinition> definitions{};
  /// Explicit operations against definitions visible to this package.
  std::vector<ContentOperation> operations{};
  /// Optional provenance origin; ordinary authored packages leave this empty.
  std::optional<SourceOrigin> sourceOrigin{};
  /// Optional persistence profile identity/version declared by this package.
  std::optional<PersistenceProfileDefinition> persistenceProfile{};
  /// Optional namespaced persistence schema versions authored by this package.
  std::vector<PersistenceSchemaDefinition> persistenceSchemas{};
  /// Optional bounded migration definitions authored by this package.
  std::vector<PersistenceMigrationDefinition> persistenceMigrations{};
  /// Optional explicit package replacement policy authorizations.
  std::vector<PersistenceReplacementDefinition> persistenceReplacements{};

  friend bool operator==(const ContentPackage&, const ContentPackage&) = default;
};

/// @brief Validates a logical package manifest structurally.
/// @param package Package to validate.
/// @param limits Length and per-package count limits.
/// @return Status::Ok(); validation diagnostics naming the package context for invalid
/// identifiers, duplicate namespaces/dependencies/definitions/operations, unowned
/// definition namespaces, definition family mismatches, malformed operations/references
/// or invalid source origin; resource_exhausted/`content.limit_exceeded` when a count
/// limit is exceeded.
[[nodiscard]] Core::Status ValidatePackage(const ContentPackage& package, const ContentLimits& limits = {});

/// @brief Validated one-version-per-package catalog independent of insertion order.
///
/// The catalog owns validated `ContentPackage` values sorted by package identity.
/// Failed additions leave the catalog unchanged. Insertion order has no influence on
/// resolution order, fingerprints or trace output.
class PackageCatalog final
{
public:
  /// @brief Constructs an empty catalog with validation limits.
  /// @param limits Limits applied to package validation when `add` is called.
  explicit PackageCatalog(ContentLimits limits = {});

  /// @brief Validates and inserts one package manifest.
  /// @param package Manifest to validate and own.
  /// @return Status::Ok(); validation status from `ValidatePackage`; validation/
  /// `content.duplicate_package` when this package identity already exists.
  /// @post On success the package is stored and `Size()` increases by one; on any
  /// non-ok status the catalog is unchanged. Allocation failure propagates.
  [[nodiscard]] Core::Status Add(ContentPackage package);

  /// @brief Finds a package by identity.
  /// @param id Package identity.
  /// @return Pointer owned by this catalog, or null when absent.
  [[nodiscard]] const ContentPackage* Find(const PackageID& id) const noexcept;
  /// @brief Returns all stored packages sorted by package identity.
  /// @return Reference valid until the next non-const catalog operation or destruction.
  [[nodiscard]] const std::vector<ContentPackage>& Packages() const noexcept { return packages_; }
  /// @brief Returns the number of stored packages.
  [[nodiscard]] std::size_t Size() const noexcept { return packages_.size(); }
  /// @brief Returns the limits applied to package validation.
  [[nodiscard]] const ContentLimits& Limits() const noexcept { return limits_; }

private:
  ContentLimits limits_{};
  std::vector<ContentPackage> packages_{};
};

/// @brief Resolution profile selecting root packages by explicit identity.
///
/// `packages` lists selected root package identities; required and present optional
/// dependencies are added transitively by resolution. Root order is not semantic and
/// duplicate roots are rejected. Profile name is provenance metadata and does not affect
/// semantic fingerprints.
struct ContentProfile final
{
  /// Stable profile name using lowercase ASCII letters, digits, `_`, `-` or `.` and
  /// starting with a lowercase letter.
  std::string name{};
  /// Selected root package identities.
  std::vector<PackageID> packages{};

  friend bool operator==(const ContentProfile&, const ContentProfile&) = default;
};

/// @brief Resolution execution options.
struct ResolutionOptions final
{
  /// Limits used for profile/reference/history validation and global resource caps.
  /// Selected packages are also revalidated defensively against these limits.
  ContentLimits limits{};
};

} // namespace CT::Content
