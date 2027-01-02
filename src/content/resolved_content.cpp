#include <ct/content/resolved_content.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CT::Content
{

namespace
{

} // namespace

const char* ToString(DefinitionStatus status) noexcept
{
  switch (status)
  {
    case DefinitionStatus::Resolved:
      return "resolved";
    case DefinitionStatus::Disabled:
      return "disabled";
    case DefinitionStatus::Removed:
      return "removed";
  }
  return "resolved";
}

const char* ToString(CompositionHistoryOperation operation) noexcept
{
  switch (operation)
  {
    case CompositionHistoryOperation::Add:
      return "add";
    case CompositionHistoryOperation::Replace:
      return "replace";
    case CompositionHistoryOperation::Overlay:
      return "overlay";
    case CompositionHistoryOperation::Disable:
      return "disable";
    case CompositionHistoryOperation::Remove:
      return "remove";
  }
  return "add";
}

ResolvedContent::ResolvedContent(std::string profileName, std::vector<ResolvedPackageRecord> packages,
                                 std::vector<ResolvedDefinition> definitions,
                                 std::vector<DefinitionProvenance> provenanceRecords, std::string semanticText,
                                 std::string provenanceText)
    : profileName_(std::move(profileName))
    , packages_(std::move(packages))
    , definitions_(std::move(definitions))
    , provenanceRecords_(std::move(provenanceRecords))
    , semanticText_(std::move(semanticText))
    , provenanceText_(std::move(provenanceText))
    , semanticFingerprint_(Core::FNV1a64(semanticText_))
    , provenanceFingerprint_(Core::FNV1a64(provenanceText_))
    , revision_("ct-content-v1-" + Core::HexU64(semanticFingerprint_))
{
}

const ContentDefinition* ResolvedContent::Find(const ContentID& id) const noexcept
{
  if (!id.Valid())
    return nullptr;
  const auto iterator = std::lower_bound(definitions_.begin(), definitions_.end(), id,
                                         [](const ResolvedDefinition& definition, const ContentID& target)
                                         { return DefinitionID(definition.definition) < target; });
  if (iterator == definitions_.end() || DefinitionID(iterator->definition) != id)
    return nullptr;
  return &iterator->definition;
}

const SyntheticTraitDefinition* ResolvedContent::FindTrait(const ContentID& id) const noexcept
{
  const ContentDefinition* definition = Find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<SyntheticTraitDefinition>(definition);
}

const SyntheticOptionDefinition* ResolvedContent::FindOption(const ContentID& id) const noexcept
{
  const ContentDefinition* definition = Find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<SyntheticOptionDefinition>(definition);
}

const DefinitionProvenance* ResolvedContent::Provenance(const ContentID& id) const noexcept
{
  if (!id.Valid())
    return nullptr;
  const auto iterator =
    std::lower_bound(provenanceRecords_.begin(), provenanceRecords_.end(), id,
                     [](const DefinitionProvenance& record, const ContentID& target) { return record.id < target; });
  if (iterator == provenanceRecords_.end() || iterator->id != id)
    return nullptr;
  return &(*iterator);
}

} // namespace CT::Content
