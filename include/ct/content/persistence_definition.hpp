#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

/// @brief Authored package metadata for namespaced state schemas and bounded migrations.
///
/// These declarations are optional package metadata. They are parsed and validated with
/// the package manifest but are not gameplay definitions and do not alter resolved
/// semantic content revisions or accepted M2–M8 reference outputs. They are provisional
/// M9 persistence contracts.
namespace CT::Content
{

/// @brief Maximum byte length of a namespaced state field name.
inline constexpr std::size_t PersistenceFieldNameLength = 64u;
/// @brief Maximum number of fields in one namespaced state schema.
inline constexpr std::size_t MaxPersistenceSchemaFields = 64u;
/// @brief Maximum number of schema versions declared by one package.
inline constexpr std::size_t MaxPersistenceSchemasPerPackage = 64u;
/// @brief Maximum number of migration definitions declared by one package.
inline constexpr std::size_t MaxPersistenceMigrationsPerPackage = 128u;
/// @brief Maximum number of operations in one migration definition.
inline constexpr std::size_t MaxPersistenceMigrationOperations = 128u;
/// @brief Maximum number of explicit package replacement declarations per package.
inline constexpr std::size_t MaxPersistenceReplacementsPerPackage = 16u;
/// @brief Maximum UTF-8 byte length declared for a namespaced text field.
inline constexpr std::size_t MaxPersistenceTextBytes = 4096u;

/// @brief Typed value kinds supported by validated namespaced state fields.
enum class PersistenceFieldType : std::uint8_t
{
  /// Signed 64-bit integer with declared inclusive bounds.
  Integer,
  /// Boolean value.
  Boolean,
  /// Bounded UTF-8 text value.
  Text,
  /// Typed content identity reference.
  Reference,
};

/// @brief Returns the canonical lowercase token for a persistence field type.
[[nodiscard]] const char* ToString(PersistenceFieldType type) noexcept;

/// @brief Parses one canonical persistence field type token.
[[nodiscard]] Core::Status ParsePersistenceFieldType(std::string_view text, PersistenceFieldType& out);

/// @brief Authored schema field declaration.
struct PersistenceFieldDefinition final
{
  /// Lowercase field name unique within one schema version.
  std::string name{};
  /// Typed value kind.
  PersistenceFieldType type{PersistenceFieldType::Integer};
  /// Inclusive minimum for `Integer` fields; zero otherwise.
  std::int64_t minimum{0};
  /// Inclusive maximum for `Integer` fields; zero otherwise.
  std::int64_t maximum{0};
  /// Maximum UTF-8 byte length for `Text` fields; zero otherwise.
  std::size_t maxBytes{0};
  /// Required target family for `Reference` fields; invalid otherwise.
  ContentFamily referenceFamily{};

  friend bool operator==(const PersistenceFieldDefinition&, const PersistenceFieldDefinition&) = default;
};

/// @brief Authored schema version for one owned namespace.
struct PersistenceSchemaDefinition final
{
  /// Owned namespace described by this schema.
  ContentNamespace nameSpace{};
  /// Positive schema version.
  std::uint32_t version{1};
  /// Fields in canonical name order.
  std::vector<PersistenceFieldDefinition> fields{};

  friend bool operator==(const PersistenceSchemaDefinition&, const PersistenceSchemaDefinition&) = default;
};

/// @brief Bounded declarative migration operation kinds.
enum class PersistenceMigrationOperationKind : std::uint8_t
{
  /// Rename an existing field.
  RenameField,
  /// Remove an existing field.
  RemoveField,
  /// Add an integer field with default value and declared bounds.
  AddIntegerField,
  /// Add a boolean field with default value.
  AddBooleanField,
  /// Add a text field with default value and maximum byte length.
  AddTextField,
  /// Add a signed value to an existing integer field with overflow checks.
  TransformAdd,
  /// Set an existing integer field to an exact value.
  TransformSet,
  /// Clamp an existing integer field to inclusive bounds.
  TransformClamp,
  /// Replace an existing reference value through an explicit content mapping.
  RemapReference,
};

/// @brief Decoded declarative migration operation.
struct PersistenceMigrationOperation final
{
  /// Operation kind.
  PersistenceMigrationOperationKind kind{PersistenceMigrationOperationKind::RenameField};
  /// Existing or newly added field name, depending on kind.
  std::string field{};
  /// New field name for rename operations.
  std::string targetField{};
  /// Default or assigned integer value for add/set operations.
  std::int64_t value{0};
  /// Inclusive minimum for add-integer/clamp operations.
  std::int64_t minimum{0};
  /// Inclusive maximum for add-integer/clamp operations.
  std::int64_t maximum{0};
  /// Default text for add-text operations.
  std::string text{};
  /// Maximum UTF-8 byte length for add-text operations.
  std::size_t maxBytes{0};
  /// Existing content reference for remap operations.
  ContentID oldReference{};
  /// Replacement content reference for remap operations.
  ContentID newReference{};

  friend bool operator==(const PersistenceMigrationOperation&, const PersistenceMigrationOperation&) = default;
};

/// @brief Authored migration definition between namespace/schema version pairs.
struct PersistenceMigrationDefinition final
{
  /// Source namespace.
  ContentNamespace sourceNamespace{};
  /// Positive source schema version.
  std::uint32_t sourceVersion{1};
  /// Target namespace; equals source for ordinary version transitions.
  ContentNamespace targetNamespace{};
  /// Positive target schema version.
  std::uint32_t targetVersion{1};
  /// Ordered bounded operations applied deterministically.
  std::vector<PersistenceMigrationOperation> operations{};

  friend bool operator==(const PersistenceMigrationDefinition&, const PersistenceMigrationDefinition&) =
    default;
};

/// @brief Explicit authorization to replace a saved package and transfer namespace state.
struct PersistenceReplacementDefinition final
{
  /// Saved package identity replaced by the declaring package.
  PackageID replacedPackage{};
  /// Exact saved package version replaced by this declaration.
  PackageVersion replacedVersion{};
  /// Saved namespace whose retained state may be transferred.
  ContentNamespace sourceNamespace{};
  /// Destination namespace owned by the declaring package.
  ContentNamespace targetNamespace{};

  friend bool operator==(const PersistenceReplacementDefinition&, const PersistenceReplacementDefinition&) =
    default;
};

/// @brief Authored profile identity and persistence compatibility version.
struct PersistenceProfileDefinition final
{
  /// Valid resolution profile name.
  std::string name{};
  /// Positive persistence profile version.
  std::uint32_t version{1};

  friend bool operator==(const PersistenceProfileDefinition&, const PersistenceProfileDefinition&) = default;
};

} // namespace CT::Content
