#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/core/hash.hpp>
#include <ct/persistence/compatibility.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Persistence
{
namespace
{

using Content::ContentDefinition;
using Content::ContentID;
using Content::ContentNamespace;
using Content::ContentPackage;
using Content::PackageID;
using Content::PersistenceMigrationDefinition;
using Content::PersistenceMigrationOperation;
using Content::PersistenceMigrationOperationKind;

struct SelectedPackage final
{
  const ContentPackage* package{nullptr};
};

struct Remap final
{
  ContentID oldReference{};
  ContentID newReference{};
};

[[nodiscard]] std::size_t DiagnosticBytes(const CompatibilityReport& report) noexcept
{
  std::size_t total = 0;
  for (const Core::Diagnostic& diagnostic : report.diagnostics)
    total += diagnostic.code.size() + diagnostic.message.size();
  return total;
}

void AddDiagnostic(CompatibilityReport& report, const SaveLimits& limits, Core::ErrorCategory category,
                   const std::string& code, const std::string& message)
{
  const std::size_t used = DiagnosticBytes(report);
  if (used >= limits.maxDiagnosticBytes)
    return;
  std::size_t remaining = limits.maxDiagnosticBytes - used;
  Core::Diagnostic diagnostic;
  diagnostic.category = category;
  diagnostic.code = code.size() <= remaining ? code : code.substr(0, remaining);
  remaining -= diagnostic.code.size();
  diagnostic.message = message.size() <= remaining ? message : message.substr(0, remaining);
  report.diagnostics.push_back(std::move(diagnostic));
}

[[nodiscard]] Core::Status Fail(CompatibilityReport& report, const SaveLimits& limits,
                                CompatibilityDisposition disposition, Core::ErrorCategory category,
                                const std::string& code, const std::string& message)
{
  report.disposition = disposition;
  report.loadable = false;
  AddDiagnostic(report, limits, category, code, message);
  const std::size_t allowed =
    limits.maxDiagnosticBytes > code.size() + message.size()
      ? message.size()
      : (limits.maxDiagnosticBytes > code.size() ? limits.maxDiagnosticBytes - code.size() : 0u);
  return Core::Status::Error(category, code, message.substr(0, allowed));
}

void AddNotice(CompatibilityReport& report, const SaveLimits& limits, Core::ErrorCategory category,
               const std::string& code, const std::string& message)
{
  AddDiagnostic(report, limits, category, code, message);
}

[[nodiscard]] const ContentPackage* FindSelectedPackage(const Content::ResolvedContent& resolved,
                                                        const Content::PackageCatalog& catalog,
                                                        const PackageID& id) noexcept
{
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
    if (record.id == id)
      return catalog.Find(id);
  return nullptr;
}

[[nodiscard]] bool PackageOwns(const ContentPackage& package, const ContentNamespace& nameSpace) noexcept
{
  return std::find(package.ownedNamespaces.begin(), package.ownedNamespaces.end(), nameSpace) !=
         package.ownedNamespaces.end();
}

[[nodiscard]] Core::Status ResolveDestinationProfileVersion(const Content::ResolvedContent& resolved,
                                                            const Content::PackageCatalog& catalog,
                                                            const std::string& profileName, std::uint32_t& out,
                                                            bool& found)
{
  found = false;
  out = 0;
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
  {
    const ContentPackage* package = catalog.Find(record.id);
    if (package == nullptr || !package->persistenceProfile.has_value() ||
        package->persistenceProfile->name != profileName)
      continue;
    if (found && out != package->persistenceProfile->version)
      return Core::Status::Error(Core::ErrorCategory::Validation, "save.ambiguous_profile",
                                 "Selected packages declare conflicting versions for persistence profile '" +
                                   profileName + "'");
    out = package->persistenceProfile->version;
    found = true;
  }
  return Core::Status::Ok();
}

[[nodiscard]] const Content::PersistenceSchemaDefinition* FindSourceSchema(const Content::PackageCatalog& catalog,
                                                                           const ContentPackage* preferred,
                                                                           const ContentNamespace& nameSpace,
                                                                           std::uint32_t version, bool& ambiguous)
{
  ambiguous = false;
  if (preferred != nullptr)
    if (const Content::PersistenceSchemaDefinition* schema = FindSchema(*preferred, nameSpace, version))
      return schema;
  const Content::PersistenceSchemaDefinition* found = nullptr;
  for (const ContentPackage& package : catalog.Packages())
  {
    const Content::PersistenceSchemaDefinition* schema = FindSchema(package, nameSpace, version);
    if (schema == nullptr)
      continue;
    if (found != nullptr && !(*found == *schema))
    {
      ambiguous = true;
      return nullptr;
    }
    if (found == nullptr)
      found = schema;
  }
  return found;
}

void CollectMigrations(const Content::ResolvedContent& resolved, const Content::PackageCatalog& catalog,
                       std::vector<const PersistenceMigrationDefinition*>& out)
{
  out.clear();
  std::vector<const ContentPackage*> selected;
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
    if (const ContentPackage* package = catalog.Find(record.id))
      if (std::find(selected.begin(), selected.end(), package) == selected.end())
        selected.push_back(package);
  for (const ContentPackage* package : selected)
    for (const PersistenceMigrationDefinition& migration : package->persistenceMigrations)
      out.push_back(&migration);
}

[[nodiscard]] Core::Status ResolveChain(const std::vector<const PersistenceMigrationDefinition*>& migrations,
                                        const ContentNamespace& sourceNamespace, std::uint32_t sourceVersion,
                                        const ContentNamespace& targetNamespace, std::uint32_t targetVersion,
                                        const SaveLimits& limits,
                                        std::vector<const PersistenceMigrationDefinition*>& out,
                                        CompatibilityDisposition& failureDisposition, std::string& failureCode,
                                        std::string& failureMessage)
{
  out.clear();
  if (sourceNamespace == targetNamespace && sourceVersion == targetVersion)
    return Core::Status::Ok();
  if (sourceNamespace == targetNamespace && sourceVersion > targetVersion)
  {
    failureDisposition = CompatibilityDisposition::IncompatibleVersion;
    failureCode = "save.future_schema";
    failureMessage = "Saved schema version " + std::to_string(sourceVersion) + " for namespace '" +
                     sourceNamespace.Value() + "' is newer than destination schema version " +
                     std::to_string(targetVersion);
    return Core::Status::Error(Core::ErrorCategory::Refused, failureCode, failureMessage);
  }

  ContentNamespace currentNamespace = sourceNamespace;
  std::uint32_t currentVersion = sourceVersion;
  std::size_t totalWork = 0;
  std::vector<std::pair<ContentNamespace, std::uint32_t>> visited{};
  visited.emplace_back(currentNamespace, currentVersion);
  while (true)
  {
    if (currentNamespace == targetNamespace && currentVersion == targetVersion)
      return Core::Status::Ok();
    std::vector<const PersistenceMigrationDefinition*> edges;
    for (const PersistenceMigrationDefinition* migration : migrations)
      if (migration->sourceNamespace == currentNamespace && migration->sourceVersion == currentVersion)
        edges.push_back(migration);
    if (edges.empty())
    {
      failureDisposition = CompatibilityDisposition::MissingMigration;
      failureCode = "save.missing_migration";
      failureMessage = "No migration from '" + currentNamespace.Value() + "' version " +
                       std::to_string(currentVersion) + " to target '" + targetNamespace.Value() + "' version " +
                       std::to_string(targetVersion);
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
    if (edges.size() > 1u)
    {
      failureDisposition = CompatibilityDisposition::AmbiguousMigration;
      failureCode = "save.ambiguous_migration";
      failureMessage = "Multiple migration definitions start at '" + currentNamespace.Value() + "' version " +
                       std::to_string(currentVersion);
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
    const PersistenceMigrationDefinition& edge = *edges.front();
    if (out.size() + 1u > limits.maxMigrationChainLength)
    {
      failureDisposition = CompatibilityDisposition::MigrationResourceExhausted;
      failureCode = "save.migration_chain_limit";
      failureMessage =
        "Migration chain exceeds configured maximum length " + std::to_string(limits.maxMigrationChainLength);
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, failureCode, failureMessage);
    }
    if (edge.operations.size() > limits.maxMigrationOperations)
    {
      failureDisposition = CompatibilityDisposition::MigrationResourceExhausted;
      failureCode = "save.migration_operation_limit";
      failureMessage =
        "Migration definition exceeds configured operation limit " + std::to_string(limits.maxMigrationOperations);
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, failureCode, failureMessage);
    }
    if (edge.operations.size() + 1u > limits.maxMigrationWork - std::min(totalWork, limits.maxMigrationWork))
    {
      failureDisposition = CompatibilityDisposition::MigrationResourceExhausted;
      failureCode = "save.migration_work_limit";
      failureMessage = "Migration chain exceeds configured total work limit " + std::to_string(limits.maxMigrationWork);
      return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, failureCode, failureMessage);
    }
    totalWork += edge.operations.size() + 1u;
    const std::pair<ContentNamespace, std::uint32_t> target(edge.targetNamespace, edge.targetVersion);
    if (std::find(visited.begin(), visited.end(), target) != visited.end())
    {
      failureDisposition = CompatibilityDisposition::CyclicMigration;
      failureCode = "save.cyclic_migration";
      failureMessage = "Migration chain revisits namespace '" + edge.targetNamespace.Value() + "' version " +
                       std::to_string(edge.targetVersion);
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
    if (edge.sourceNamespace == edge.targetNamespace && edge.targetVersion <= edge.sourceVersion)
    {
      failureDisposition = CompatibilityDisposition::IncompatibleVersion;
      failureCode = "save.migration_downgrade";
      failureMessage = "Migration definition downgrades or repeats namespace '" + edge.sourceNamespace.Value() +
                       "' version " + std::to_string(edge.sourceVersion);
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
    out.push_back(&edge);
    visited.push_back(target);
    currentNamespace = edge.targetNamespace;
    currentVersion = edge.targetVersion;
  }
}

[[nodiscard]] bool CheckedAdd(std::int64_t left, std::int64_t right, std::int64_t& out) noexcept
{
  if (right > 0 && left > std::numeric_limits<std::int64_t>::max() - right)
    return false;
  if (right < 0 && left < std::numeric_limits<std::int64_t>::min() - right)
    return false;
  out = left + right;
  return true;
}

[[nodiscard]] NamespaceField* FindField(std::vector<NamespaceField>& fields, const std::string& name) noexcept
{
  for (NamespaceField& field : fields)
    if (field.name == name)
      return &field;
  return nullptr;
}

[[nodiscard]] Core::Status ApplyMigrationOperations(const PersistenceMigrationDefinition& migration,
                                                    std::vector<NamespaceField>& fields, std::vector<Remap>& remaps,
                                                    const SaveLimits& limits, std::string& failureCode,
                                                    std::string& failureMessage)
{
  if (migration.operations.size() > limits.maxMigrationOperations)
  {
    failureCode = "save.migration_operation_limit";
    failureMessage = "Migration operation count exceeds configured bound";
    return Core::Status::Error(Core::ErrorCategory::ResourceExhausted, failureCode, failureMessage);
  }
  for (const PersistenceMigrationOperation& operation : migration.operations)
  {
    auto fail = [&](const std::string& code, const std::string& message)
    {
      failureCode = code;
      failureMessage = message;
      return Core::Status::Error(Core::ErrorCategory::Validation, code, message);
    };
    switch (operation.kind)
    {
      case PersistenceMigrationOperationKind::RenameField:
      {
        NamespaceField* field = FindField(fields, operation.field);
        if (field == nullptr)
          return fail("save.migration_failed", "Rename source field '" + operation.field + "' is absent");
        if (FindField(fields, operation.targetField) != nullptr)
          return fail("save.migration_failed", "Rename target field '" + operation.targetField + "' already exists");
        field->name = operation.targetField;
        break;
      }
      case PersistenceMigrationOperationKind::RemoveField:
      {
        const auto iterator = std::find_if(fields.begin(), fields.end(),
                                           [&](const NamespaceField& field) { return field.name == operation.field; });
        if (iterator == fields.end())
          return fail("save.migration_failed", "Remove source field '" + operation.field + "' is absent");
        fields.erase(iterator);
        break;
      }
      case PersistenceMigrationOperationKind::AddIntegerField:
      {
        if (FindField(fields, operation.field) != nullptr)
          return fail("save.migration_failed", "Added field '" + operation.field + "' already exists");
        if (operation.minimum > operation.maximum || operation.value < operation.minimum ||
            operation.value > operation.maximum)
          return fail("save.migration_failed", "Added integer field '" + operation.field + "' has invalid bounds");
        fields.push_back(NamespaceField{operation.field, operation.value});
        break;
      }
      case PersistenceMigrationOperationKind::AddBooleanField:
      {
        if (FindField(fields, operation.field) != nullptr)
          return fail("save.migration_failed", "Added field '" + operation.field + "' already exists");
        fields.push_back(NamespaceField{operation.field, operation.value != 0});
        break;
      }
      case PersistenceMigrationOperationKind::AddTextField:
      {
        if (FindField(fields, operation.field) != nullptr)
          return fail("save.migration_failed", "Added field '" + operation.field + "' already exists");
        if (operation.maxBytes == 0u || operation.text.size() > operation.maxBytes)
          return fail("save.migration_failed", "Added text field '" + operation.field + "' has invalid default");
        fields.push_back(NamespaceField{operation.field, operation.text});
        break;
      }
      case PersistenceMigrationOperationKind::TransformAdd:
      {
        NamespaceField* field = FindField(fields, operation.field);
        const std::int64_t* value = field == nullptr ? nullptr : std::get_if<std::int64_t>(&field->value);
        if (field == nullptr || value == nullptr)
          return fail("save.migration_failed",
                      "Transform-add field '" + operation.field + "' is absent or not an integer");
        std::int64_t sum = 0;
        if (!CheckedAdd(*value, operation.value, sum))
          return fail("save.migration_failed", "Transform-add on field '" + operation.field + "' overflows int64");
        field->value = sum;
        break;
      }
      case PersistenceMigrationOperationKind::TransformSet:
      {
        NamespaceField* field = FindField(fields, operation.field);
        const std::int64_t* value = field == nullptr ? nullptr : std::get_if<std::int64_t>(&field->value);
        if (field == nullptr || value == nullptr)
          return fail("save.migration_failed",
                      "Transform-set field '" + operation.field + "' is absent or not an integer");
        (void)value;
        field->value = operation.value;
        break;
      }
      case PersistenceMigrationOperationKind::TransformClamp:
      {
        NamespaceField* field = FindField(fields, operation.field);
        std::int64_t* value = field == nullptr ? nullptr : std::get_if<std::int64_t>(&field->value);
        if (field == nullptr || value == nullptr)
          return fail("save.migration_failed",
                      "Transform-clamp field '" + operation.field + "' is absent or not an integer");
        if (operation.minimum > operation.maximum)
          return fail("save.migration_failed",
                      "Transform-clamp on field '" + operation.field + "' has inverted bounds");
        *value = std::clamp(*value, operation.minimum, operation.maximum);
        break;
      }
      case PersistenceMigrationOperationKind::RemapReference:
      {
        NamespaceField* field = FindField(fields, operation.field);
        const ContentID* value = field == nullptr ? nullptr : std::get_if<ContentID>(&field->value);
        if (field == nullptr || value == nullptr)
          return fail("save.migration_failed", "Remap field '" + operation.field + "' is absent or not a reference");
        if (operation.oldReference.NamespaceName() != migration.sourceNamespace ||
            operation.newReference.NamespaceName() != migration.targetNamespace)
          return fail("save.migration_scope", "Remap operation on field '" + operation.field +
                                                "' escapes the migration source/target namespace ownership");
        if (*value == operation.oldReference)
          field->value = operation.newReference;
        remaps.push_back(Remap{operation.oldReference, operation.newReference});
        break;
      }
    }
  }
  std::sort(fields.begin(), fields.end(),
            [](const NamespaceField& first, const NamespaceField& second) { return first.name < second.name; });
  return Core::Status::Ok();
}

[[nodiscard]] ContentID RemapContentID(ContentID value, const std::vector<Remap>& remaps)
{
  for (const Remap& remap : remaps)
    if (value == remap.oldReference)
      value = remap.newReference;
  return value;
}

[[nodiscard]] Core::Status ApplyRemapsToCampaign(Campaign::CampaignPersistentState& campaign,
                                                 const std::vector<Remap>& remaps, std::string& failureCode,
                                                 std::string& failureMessage)
{
  if (remaps.empty())
    return Core::Status::Ok();
  campaign.currentStage = RemapContentID(campaign.currentStage, remaps);
  if (campaign.outcome.has_value())
    campaign.outcome = RemapContentID(*campaign.outcome, remaps);
  if (campaign.fieldWorld.has_value())
    campaign.fieldWorld = RemapContentID(*campaign.fieldWorld, remaps);
  if (campaign.presentationShow.has_value())
    campaign.presentationShow = RemapContentID(*campaign.presentationShow, remaps);
  for (Campaign::CampaignStateCounter& counter : campaign.counters)
    counter.id = RemapContentID(counter.id, remaps);
  for (Campaign::CampaignStateFlag& flag : campaign.flags)
    flag.id = RemapContentID(flag.id, remaps);
  std::sort(campaign.counters.begin(), campaign.counters.end(),
            [](const Campaign::CampaignStateCounter& first, const Campaign::CampaignStateCounter& second)
            { return first.id < second.id; });
  std::sort(campaign.flags.begin(), campaign.flags.end(),
            [](const Campaign::CampaignStateFlag& first, const Campaign::CampaignStateFlag& second)
            { return first.id < second.id; });
  for (std::size_t index = 1; index < campaign.counters.size(); ++index)
    if (campaign.counters[index - 1u].id == campaign.counters[index].id)
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate campaign counter identities";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  for (std::size_t index = 1; index < campaign.flags.size(); ++index)
    if (campaign.flags[index - 1u].id == campaign.flags[index].id)
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate campaign flag identities";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  for (Battle::BattleCampaignState::RosterEntry& entry : campaign.battle.roster)
  {
    entry.character = RemapContentID(entry.character, remaps);
    for (ContentID& equipment : entry.equipment)
      equipment = RemapContentID(equipment, remaps);
    std::sort(entry.equipment.begin(), entry.equipment.end());
    if (std::adjacent_find(entry.equipment.begin(), entry.equipment.end()) != entry.equipment.end())
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate roster equipment identities";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  }
  std::sort(campaign.battle.roster.begin(), campaign.battle.roster.end(),
            [](const Battle::BattleCampaignState::RosterEntry& first,
               const Battle::BattleCampaignState::RosterEntry& second) { return first.character < second.character; });
  for (std::size_t index = 1; index < campaign.battle.roster.size(); ++index)
    if (campaign.battle.roster[index - 1u].character == campaign.battle.roster[index].character)
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate roster character identities";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  for (auto& [id, total] : campaign.battle.counterTotals)
  {
    (void)total;
    id = RemapContentID(id, remaps);
  }
  std::sort(campaign.battle.counterTotals.begin(), campaign.battle.counterTotals.end(),
            [](const auto& first, const auto& second) { return first.first < second.first; });
  for (std::size_t index = 1; index < campaign.battle.counterTotals.size(); ++index)
    if (campaign.battle.counterTotals[index - 1u].first == campaign.battle.counterTotals[index].first)
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate battle counter totals";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  for (auto& [id, value] : campaign.battle.flagValues)
  {
    (void)value;
    id = RemapContentID(id, remaps);
  }
  std::sort(campaign.battle.flagValues.begin(), campaign.battle.flagValues.end(),
            [](const auto& first, const auto& second) { return first.first < second.first; });
  for (std::size_t index = 1; index < campaign.battle.flagValues.size(); ++index)
    if (campaign.battle.flagValues[index - 1u].first == campaign.battle.flagValues[index].first)
    {
      failureCode = "save.migration_failed";
      failureMessage = "Reference remapping produced duplicate battle flag values";
      return Core::Status::Error(Core::ErrorCategory::Validation, failureCode, failureMessage);
    }
  for (Scripting::EventContextSnapshot& context : campaign.eventRuntime.contexts)
  {
    context.eventID = RemapContentID(context.eventID, remaps);
    context.scriptID = RemapContentID(context.scriptID, remaps);
  }
  return Core::Status::Ok();
}

struct SectionPreparation final
{
  bool success{false};
  bool migrated{false};
  NamespaceSection section{};
  std::vector<Remap> remaps{};
  std::vector<std::string> steps{};
  CompatibilityDisposition disposition{CompatibilityDisposition::InvalidSavedState};
  Core::ErrorCategory category{Core::ErrorCategory::Validation};
  std::string code{};
  std::string message{};
};

[[nodiscard]] SectionPreparation
PrepareActiveSection(const NamespaceSection& source, const ContentPackage& destinationPackage,
                     const ContentNamespace& targetNamespace, std::uint32_t targetVersion,
                     const Content::PackageCatalog& catalog,
                     const std::vector<const PersistenceMigrationDefinition*>& migrations, const SaveLimits& limits)
{
  SectionPreparation result;
  result.section = source;
  const ContentPackage* preferred = catalog.Find(source.ownerPackage);
  bool ambiguousSchema = false;
  const Content::PersistenceSchemaDefinition* sourceSchema =
    FindSourceSchema(catalog, preferred, source.nameSpace, source.schemaVersion, ambiguousSchema);
  if (ambiguousSchema)
  {
    result.disposition = CompatibilityDisposition::AmbiguousMigration;
    result.code = "save.ambiguous_schema";
    result.message = "Multiple conflicting source schemas declare namespace '" + source.nameSpace.Value() +
                     "' version " + std::to_string(source.schemaVersion);
    return result;
  }
  if (sourceSchema == nullptr)
  {
    result.disposition = CompatibilityDisposition::UnsupportedSchema;
    result.code = "save.unsupported_schema";
    result.message = "No schema declaration validates source namespace '" + source.nameSpace.Value() + "' version " +
                     std::to_string(source.schemaVersion);
    return result;
  }
  if (Core::Status status = ValidateSectionAgainstSchema(source, *sourceSchema, limits); !status.IsOk())
  {
    result.disposition = CompatibilityDisposition::InvalidSavedState;
    result.category = status.Diagnostics().front().category;
    result.code = "save.source_validation_failed";
    result.message = "Source section '" + source.nameSpace.Value() +
                     "' failed source validation: " + status.Diagnostics().front().message;
    return result;
  }

  const bool sameTarget = source.nameSpace == targetNamespace && source.schemaVersion == targetVersion;
  if (sameTarget)
  {
    const Content::PersistenceSchemaDefinition* schema = FindSchema(destinationPackage, targetNamespace, targetVersion);
    if (schema == nullptr)
    {
      result.disposition = CompatibilityDisposition::UnsupportedSchema;
      result.code = "save.unsupported_schema";
      result.message = "Destination package has no schema declaration for namespace '" + targetNamespace.Value() +
                       "' version " + std::to_string(targetVersion);
      return result;
    }
    if (Core::Status status = ValidateSectionAgainstSchema(source, *schema, limits); !status.IsOk())
    {
      result.disposition = CompatibilityDisposition::InvalidSavedState;
      result.category = status.Diagnostics().front().category;
      result.code = "save.destination_validation_failed";
      result.message = "Section '" + source.nameSpace.Value() +
                       "' failed destination validation: " + status.Diagnostics().front().message;
      return result;
    }
    result.section.ownerPackage = destinationPackage.id;
    result.section.ownerPackageVersion = destinationPackage.version;
    result.section.state = NamespaceSectionState::Active;
    result.success = true;
    result.disposition = CompatibilityDisposition::DirectlyCompatible;
    return result;
  }

  if (source.nameSpace == targetNamespace && source.schemaVersion > targetVersion)
  {
    result.disposition = CompatibilityDisposition::IncompatibleVersion;
    result.code = "save.future_schema";
    result.message = "Saved namespace '" + source.nameSpace.Value() + "' version " +
                     std::to_string(source.schemaVersion) + " is newer than destination version " +
                     std::to_string(targetVersion);
    return result;
  }

  std::vector<const PersistenceMigrationDefinition*> chain;
  if (Core::Status status = ResolveChain(migrations, source.nameSpace, source.schemaVersion, targetNamespace,
                                         targetVersion, limits, chain, result.disposition, result.code, result.message);
      !status.IsOk())
    return result;

  std::vector<NamespaceField> fields = source.fields;
  std::vector<Remap> localRemaps;
  std::size_t work = 0;
  for (const PersistenceMigrationDefinition* migration : chain)
  {
    if (migration->operations.size() + 1u > limits.maxMigrationWork - std::min(work, limits.maxMigrationWork))
    {
      result.disposition = CompatibilityDisposition::MigrationResourceExhausted;
      result.category = Core::ErrorCategory::ResourceExhausted;
      result.code = "save.migration_work_limit";
      result.message = "Migration chain exceeds configured total work limit";
      return result;
    }
    work += migration->operations.size() + 1u;
    if (Core::Status status =
          ApplyMigrationOperations(*migration, fields, localRemaps, limits, result.code, result.message);
        !status.IsOk())
    {
      result.disposition = CompatibilityDisposition::InvalidSavedState;
      result.category = status.Diagnostics().front().category;
      return result;
    }
    result.steps.push_back(migration->sourceNamespace.Value() + ":v" + std::to_string(migration->sourceVersion) + "->" +
                           migration->targetNamespace.Value() + ":v" + std::to_string(migration->targetVersion));
  }

  NamespaceSection migrated;
  migrated.nameSpace = targetNamespace;
  migrated.ownerPackage = destinationPackage.id;
  migrated.ownerPackageVersion = destinationPackage.version;
  migrated.schemaVersion = targetVersion;
  migrated.state = NamespaceSectionState::Active;
  migrated.fields = std::move(fields);
  const Content::PersistenceSchemaDefinition* destinationSchema =
    FindSchema(destinationPackage, targetNamespace, targetVersion);
  if (destinationSchema == nullptr)
  {
    result.disposition = CompatibilityDisposition::UnsupportedSchema;
    result.code = "save.unsupported_schema";
    result.message = "Destination package has no schema declaration for migrated namespace '" +
                     targetNamespace.Value() + "' version " + std::to_string(targetVersion);
    return result;
  }
  if (Core::Status status = ValidateSectionAgainstSchema(migrated, *destinationSchema, limits); !status.IsOk())
  {
    result.disposition = CompatibilityDisposition::InvalidSavedState;
    result.category = status.Diagnostics().front().category;
    result.code = "save.destination_validation_failed";
    result.message = "Migrated section '" + targetNamespace.Value() +
                     "' failed destination validation: " + status.Diagnostics().front().message;
    return result;
  }
  result.section = std::move(migrated);
  result.remaps = std::move(localRemaps);
  result.migrated = true;
  result.success = true;
  result.disposition = CompatibilityDisposition::CompatibleAfterMigration;
  return result;
}

struct ReplacementMatch final
{
  const ContentPackage* package{nullptr};
  const Content::PersistenceReplacementDefinition* declaration{nullptr};
};

[[nodiscard]] std::vector<ReplacementMatch> FindReplacements(const Content::ResolvedContent& resolved,
                                                             const Content::PackageCatalog& catalog,
                                                             const NamespaceSection& section,
                                                             const Content::PackageVersion* savedVersion)
{
  std::vector<ReplacementMatch> matches;
  if (savedVersion == nullptr)
    return matches;
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
  {
    const ContentPackage* package = catalog.Find(record.id);
    if (package == nullptr)
      continue;
    for (const Content::PersistenceReplacementDefinition& replacement : package->persistenceReplacements)
      if (replacement.replacedPackage == section.ownerPackage && replacement.replacedVersion == *savedVersion &&
          replacement.sourceNamespace == section.nameSpace)
        matches.push_back(ReplacementMatch{package, &replacement});
  }
  return matches;
}

} // namespace

const char* ToString(CompatibilityDisposition disposition) noexcept
{
  switch (disposition)
  {
    case CompatibilityDisposition::DirectlyCompatible:
      return "directly_compatible";
    case CompatibilityDisposition::CompatibleAfterMigration:
      return "compatible_after_migration";
    case CompatibilityDisposition::InactiveStateRetained:
      return "inactive_state_retained";
    case CompatibilityDisposition::MissingRequiredContent:
      return "missing_required_content";
    case CompatibilityDisposition::UnsupportedSchema:
      return "unsupported_schema";
    case CompatibilityDisposition::IncompatibleVersion:
      return "incompatible_version";
    case CompatibilityDisposition::AmbiguousMigration:
      return "ambiguous_migration";
    case CompatibilityDisposition::MissingMigration:
      return "missing_migration";
    case CompatibilityDisposition::CyclicMigration:
      return "cyclic_migration";
    case CompatibilityDisposition::MigrationResourceExhausted:
      return "migration_resource_exhausted";
    case CompatibilityDisposition::UnsupportedProfileTransition:
      return "unsupported_profile_transition";
    case CompatibilityDisposition::InvalidSavedState:
      return "invalid_saved_state";
  }
  return "invalid_saved_state";
}

bool IsLoadable(CompatibilityDisposition disposition) noexcept
{
  return disposition == CompatibilityDisposition::DirectlyCompatible ||
         disposition == CompatibilityDisposition::CompatibleAfterMigration ||
         disposition == CompatibilityDisposition::InactiveStateRetained;
}

Core::Status PrepareSaveForLoad(const SaveDocument& source, const Content::ResolvedContent& resolved,
                                const Content::PackageCatalog& catalog, SaveDocument& out,
                                CompatibilityReport& outReport, const SaveLimits& limits)
{
  CompatibilityReport report;
  report.disposition = CompatibilityDisposition::InvalidSavedState;
  if (Core::Status status = ValidateSaveDocument(source, limits); !status.IsOk())
  {
    const Core::Diagnostic& diagnostic = status.Diagnostics().front();
    report.disposition =
      diagnostic.code == "save.unsupported_version" || diagnostic.code == "save.unsupported_campaign_state_schema"
        ? CompatibilityDisposition::UnsupportedSchema
        : CompatibilityDisposition::InvalidSavedState;
    AddDiagnostic(report, limits, diagnostic.category, "save.source_validation_failed",
                  "Source save validation failed: " + diagnostic.message);
    AddDiagnostic(report, limits, diagnostic.category, diagnostic.code, diagnostic.message);
    outReport = std::move(report);
    return status;
  }
  if (source.envelope.saveSchemaVersion != SaveSchemaVersion)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedSchema, Core::ErrorCategory::Unsupported,
                "save.unsupported_version", "Save schema version is not supported");
  }
  if (source.envelope.campaignStateSchemaVersion != CampaignStateSchemaVersion)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedSchema, Core::ErrorCategory::Unsupported,
                "save.unsupported_campaign_state_schema", "Campaign state schema version is not supported");
  }
  if (resolved.Revision().empty() || source.envelope.campaignID.Family().Value() != Content::CampaignDefinitionFamily)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::InvalidSavedState, Core::ErrorCategory::Validation,
                "save.invalid_destination", "Destination content or campaign identity is invalid");
  }

  const std::string& destinationProfile = resolved.ProfileName();
  if (destinationProfile.empty() || source.envelope.profileName != destinationProfile)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedProfileTransition, Core::ErrorCategory::Refused,
                "save.profile_transition",
                "Save profile '" + source.envelope.profileName +
                  "' has no explicit transition to destination "
                  "profile '" +
                  destinationProfile + "'");
  }
  std::uint32_t destinationProfileVersion = 0;
  bool profileFound = false;
  if (Core::Status status = ResolveDestinationProfileVersion(resolved, catalog, destinationProfile,
                                                             destinationProfileVersion, profileFound);
      !status.IsOk())
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedProfileTransition,
                status.Diagnostics().front().category, status.Diagnostics().front().code,
                status.Diagnostics().front().message);
  }
  if (!profileFound)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedProfileTransition, Core::ErrorCategory::Refused,
                "save.profile_unsupported",
                "Destination packages declare no persistence profile named '" + destinationProfile + "'");
  }
  if (destinationProfileVersion != source.envelope.profileVersion)
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::UnsupportedProfileTransition, Core::ErrorCategory::Refused,
                "save.profile_version",
                "Save profile version " + std::to_string(source.envelope.profileVersion) +
                  " does not match "
                  "destination profile version " +
                  std::to_string(destinationProfileVersion) + " and no profile transition is authorized");
  }

  std::vector<const PersistenceMigrationDefinition*> migrations;
  CollectMigrations(resolved, catalog, migrations);

  SaveDocument candidate = source;
  std::vector<NamespaceSection> preparedSections;
  preparedSections.reserve(source.sections.size());
  std::vector<Remap> collectedRemaps;
  bool migratedAny = false;
  bool inactiveRetained = false;
  for (const NamespaceSection& sourceSection : source.sections)
  {
    const ContentPackage* selectedPackage = FindSelectedPackage(resolved, catalog, sourceSection.ownerPackage);
    const ContentPackage* destinationOwner = nullptr;
    const ContentNamespace* targetNamespace = nullptr;
    std::uint32_t targetVersion = 0;
    const bool ownerAvailable = selectedPackage != nullptr && PackageOwns(*selectedPackage, sourceSection.nameSpace);
    if (ownerAvailable)
    {
      destinationOwner = selectedPackage;
      targetNamespace = &sourceSection.nameSpace;
      targetVersion = LatestSchemaVersion(*destinationOwner, *targetNamespace);
      if (targetVersion == 0u)
      {
        if (sourceSection.state == NamespaceSectionState::Active)
        {
          outReport = std::move(report);
          return Fail(outReport, limits, CompatibilityDisposition::UnsupportedSchema, Core::ErrorCategory::Validation,
                      "save.missing_schema",
                      "Destination owner package declares no schema for namespace '" + sourceSection.nameSpace.Value() +
                        "'");
        }
        inactiveRetained = true;
        preparedSections.push_back(sourceSection);
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.inactive_section_retained",
                  "Inactive section '" + sourceSection.nameSpace.Value() +
                    "' retained because destination declares no compatible schema");
        continue;
      }
    }
    else
    {
      if (!sourceSection.ownerPackageVersion.has_value())
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.missing_package_provenance",
                  "Retained section '" + sourceSection.nameSpace.Value() + "' owner package '" +
                    sourceSection.ownerPackage.Value() +
                    "' has no recoverable package-version provenance; replacement is not authorized");
      const std::vector<ReplacementMatch> replacements =
        FindReplacements(resolved, catalog, sourceSection,
                         sourceSection.ownerPackageVersion.has_value() ? &*sourceSection.ownerPackageVersion : nullptr);
      if (replacements.size() > 1u)
      {
        if (sourceSection.state == NamespaceSectionState::Active)
        {
          outReport = std::move(report);
          return Fail(outReport, limits, CompatibilityDisposition::AmbiguousMigration, Core::ErrorCategory::Validation,
                      "save.ambiguous_replacement",
                      "Multiple destination packages replace saved package '" + sourceSection.ownerPackage.Value() +
                        "' section '" + sourceSection.nameSpace.Value() + "'");
        }
        inactiveRetained = true;
        preparedSections.push_back(sourceSection);
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.inactive_section_retained",
                  "Inactive section '" + sourceSection.nameSpace.Value() +
                    "' retained because replacement declarations are ambiguous");
        continue;
      }
      if (replacements.empty())
      {
        if (selectedPackage != nullptr)
        {
          if (sourceSection.state == NamespaceSectionState::Active)
          {
            outReport = std::move(report);
            return Fail(outReport, limits, CompatibilityDisposition::MissingRequiredContent,
                        Core::ErrorCategory::Validation, "save.namespace_not_owned",
                        "Saved active section '" + sourceSection.nameSpace.Value() + "' owner package '" +
                          sourceSection.ownerPackage.Value() +
                          "' no longer owns the namespace and no explicit replacement authorizes a transfer");
          }
          inactiveRetained = true;
          preparedSections.push_back(sourceSection);
          AddNotice(report, limits, Core::ErrorCategory::Validation, "save.inactive_section_retained",
                    "Inactive section '" + sourceSection.nameSpace.Value() + "' owner package '" +
                      sourceSection.ownerPackage.Value() + "' no longer owns the namespace; state retained");
          continue;
        }
        NamespaceSection retained = sourceSection;
        retained.state = NamespaceSectionState::Inactive;
        inactiveRetained = true;
        preparedSections.push_back(std::move(retained));
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.missing_package",
                  "Saved section '" + sourceSection.nameSpace.Value() + "' owner package '" +
                    sourceSection.ownerPackage.Value() + "' is absent from destination content");
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.inactive_section_retained",
                  "Section '" + sourceSection.nameSpace.Value() +
                    "' retained inactive without activation or capability grant");
        continue;
      }
      destinationOwner = replacements.front().package;
      targetNamespace = &replacements.front().declaration->targetNamespace;
      targetVersion = LatestSchemaVersion(*destinationOwner, *targetNamespace);
      if (targetVersion == 0u)
      {
        if (sourceSection.state == NamespaceSectionState::Active)
        {
          outReport = std::move(report);
          return Fail(outReport, limits, CompatibilityDisposition::UnsupportedSchema, Core::ErrorCategory::Validation,
                      "save.missing_schema",
                      "Replacement package declares no schema for namespace '" + targetNamespace->Value() + "'");
        }
        inactiveRetained = true;
        preparedSections.push_back(sourceSection);
        AddNotice(report, limits, Core::ErrorCategory::Validation, "save.inactive_section_retained",
                  "Inactive section '" + sourceSection.nameSpace.Value() +
                    "' retained because replacement destination declares no schema");
        continue;
      }
    }

    SectionPreparation preparation = PrepareActiveSection(sourceSection, *destinationOwner, *targetNamespace,
                                                          targetVersion, catalog, migrations, limits);
    if (!preparation.success)
    {
      if (sourceSection.state == NamespaceSectionState::Active)
      {
        outReport = std::move(report);
        return Fail(outReport, limits, preparation.disposition, preparation.category, preparation.code,
                    preparation.message);
      }
      inactiveRetained = true;
      preparedSections.push_back(sourceSection);
      AddNotice(report, limits,
                preparation.category == Core::ErrorCategory::Refused ? Core::ErrorCategory::Validation
                                                                     : preparation.category,
                "save.inactive_section_retained",
                "Inactive section '" + sourceSection.nameSpace.Value() +
                  "' retained without activation: " + preparation.message);
      continue;
    }
    if (preparation.migrated)
    {
      migratedAny = true;
      for (std::string& step : preparation.steps)
        report.migrationSteps.push_back(std::move(step));
      collectedRemaps.insert(collectedRemaps.end(), preparation.remaps.begin(), preparation.remaps.end());
    }
    preparedSections.push_back(std::move(preparation.section));
  }

  std::sort(preparedSections.begin(), preparedSections.end(),
            [](const NamespaceSection& first, const NamespaceSection& second)
            { return first.nameSpace < second.nameSpace; });
  for (std::size_t index = 1; index < preparedSections.size(); ++index)
    if (preparedSections[index - 1u].nameSpace == preparedSections[index].nameSpace)
    {
      outReport = std::move(report);
      return Fail(outReport, limits, CompatibilityDisposition::InvalidSavedState, Core::ErrorCategory::Validation,
                  "save.duplicate_section",
                  "Compatibility transformation produced duplicate namespace section '" +
                    preparedSections[index].nameSpace.Value() + "'");
    }
  candidate.sections = std::move(preparedSections);

  std::string remapCode;
  std::string remapMessage;
  if (Core::Status status = ApplyRemapsToCampaign(candidate.campaign, collectedRemaps, remapCode, remapMessage);
      !status.IsOk())
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::InvalidSavedState, status.Diagnostics().front().category,
                remapCode.empty() ? status.Diagnostics().front().code : remapCode,
                remapMessage.empty() ? status.Diagnostics().front().message : remapMessage);
  }

  candidate.envelope.contentRevision = resolved.Revision();
  candidate.envelope.contentFingerprint = resolved.SemanticFingerprint();
  candidate.envelope.profileVersion = destinationProfileVersion;
  candidate.campaign.contentRevision = resolved.Revision();
  candidate.campaign.simulation.contentRevision = resolved.Revision();
  candidate.envelope.packages.clear();
  for (const Content::ResolvedPackageRecord& record : resolved.Packages())
    candidate.envelope.packages.push_back(SavePackageRecord{record.id, record.version});
  std::sort(candidate.envelope.packages.begin(), candidate.envelope.packages.end(),
            [](const SavePackageRecord& first, const SavePackageRecord& second) { return first.id < second.id; });
  candidate.envelope.packages.erase(std::unique(candidate.envelope.packages.begin(), candidate.envelope.packages.end(),
                                                [](const SavePackageRecord& first, const SavePackageRecord& second)
                                                { return first.id == second.id; }),
                                    candidate.envelope.packages.end());

  std::vector<Content::ContentReference> references;
  if (Core::Status status =
        RecomputeRequiredReferences(candidate.campaign, candidate.sections, resolved, catalog, references, limits);
      !status.IsOk())
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::InvalidSavedState, status.Diagnostics().front().category,
                "save.destination_validation_failed",
                "Destination reference computation failed: " + status.Diagnostics().front().message);
  }
  bool missingContent = false;
  Core::ErrorCategory missingCategory = Core::ErrorCategory::Validation;
  std::string missingCode;
  std::string missingMessage;
  for (const Content::ContentReference& reference : references)
  {
    const ReferenceAvailability availability = CheckResolvedReference(resolved, reference);
    if (availability == ReferenceAvailability::FamilyMismatch)
    {
      const ContentDefinition* definition = resolved.Find(reference.target);
      outReport = std::move(report);
      return Fail(
        outReport, limits, CompatibilityDisposition::InvalidSavedState, Core::ErrorCategory::Validation,
        "save.incompatible_family",
        "Destination definition '" + reference.target.Canonical() + "' has family '" +
          std::string(definition == nullptr ? std::string_view{} : Content::DefinitionFamilyName(*definition)) +
          "' but expected '" + reference.expectedFamily.Value() + "'");
    }
    if (availability == ReferenceAvailability::Missing)
    {
      const Content::DefinitionProvenance* provenance = resolved.Provenance(reference.target);
      const std::string code =
        provenance == nullptr ? "save.missing_definition" : "save.removed_or_disabled_definition";
      const std::string message = provenance == nullptr
                                    ? "Required content definition '" + reference.target.Canonical() + "' (family " +
                                        reference.expectedFamily.Value() + ") is absent from destination content"
                                    : "Required content definition '" + reference.target.Canonical() + "' is " +
                                        Content::ToString(provenance->status) + " in destination content";
      AddDiagnostic(report, limits, Core::ErrorCategory::Validation, code, message);
      if (!missingContent)
      {
        missingContent = true;
        missingCode = code;
        missingMessage = message;
      }
    }
  }
  if (missingContent)
  {
    report.disposition = CompatibilityDisposition::MissingRequiredContent;
    report.loadable = false;
    report.migrated = migratedAny;
    report.inactiveRetained = inactiveRetained;
    outReport = std::move(report);
    const std::size_t allowed =
      limits.maxDiagnosticBytes > missingCode.size() + missingMessage.size()
        ? missingMessage.size()
        : (limits.maxDiagnosticBytes > missingCode.size() ? limits.maxDiagnosticBytes - missingCode.size() : 0u);
    return Core::Status::Error(missingCategory, missingCode, missingMessage.substr(0, allowed));
  }
  candidate.envelope.requiredReferences = std::move(references);

  if (Core::Status status = ValidateSaveDocument(candidate, limits); !status.IsOk())
  {
    outReport = std::move(report);
    return Fail(outReport, limits, CompatibilityDisposition::InvalidSavedState, status.Diagnostics().front().category,
                "save.destination_validation_failed",
                "Destination candidate validation failed: " + status.Diagnostics().front().message);
  }

  report.migrated = migratedAny;
  report.inactiveRetained = inactiveRetained;
  report.loadable = true;
  if (migratedAny)
    report.disposition = CompatibilityDisposition::CompatibleAfterMigration;
  else if (inactiveRetained)
    report.disposition = CompatibilityDisposition::InactiveStateRetained;
  else
    report.disposition = CompatibilityDisposition::DirectlyCompatible;
  outReport = std::move(report);
  out = std::move(candidate);
  return Core::Status::Ok();
}

} // namespace CT::Persistence
