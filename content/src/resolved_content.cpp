#include <ct/content/resolved_content.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::content
{

namespace
{

constexpr std::uint64_t kFnvOffsetBasis = 0xCBF29CE484222325ULL;
constexpr std::uint64_t kFnvPrime = 0x100000001B3ULL;

std::uint64_t fnv1a64(std::string_view text) noexcept
{
  std::uint64_t hash = kFnvOffsetBasis;
  for (const char character : text)
  {
    hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(character));
    hash *= kFnvPrime;
  }
  return hash;
}

std::string format_revision(std::uint64_t fingerprint)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string result = "ct-content-v1-";
  result.reserve(result.size() + 16u);
  for (int shift = 60; shift >= 0; shift -= 4)
    result.push_back(digits[static_cast<std::size_t>((fingerprint >> static_cast<unsigned>(shift)) & 0x0Fu)]);
  return result;
}

} // namespace

const char* to_string(DefinitionStatus status) noexcept
{
  switch (status)
  {
    case DefinitionStatus::resolved:
      return "resolved";
    case DefinitionStatus::disabled:
      return "disabled";
    case DefinitionStatus::removed:
      return "removed";
  }
  return "resolved";
}

const char* to_string(CompositionHistoryOperation operation) noexcept
{
  switch (operation)
  {
    case CompositionHistoryOperation::add:
      return "add";
    case CompositionHistoryOperation::replace:
      return "replace";
    case CompositionHistoryOperation::overlay:
      return "overlay";
    case CompositionHistoryOperation::disable:
      return "disable";
    case CompositionHistoryOperation::remove:
      return "remove";
  }
  return "add";
}

ResolvedContent::ResolvedContent(std::string profile_name, std::vector<ResolvedPackageRecord> packages,
                                 std::vector<ResolvedDefinition> definitions,
                                 std::vector<DefinitionProvenance> provenance_records, std::string semantic_text,
                                 std::string provenance_text)
    : profile_name_(std::move(profile_name))
    , packages_(std::move(packages))
    , definitions_(std::move(definitions))
    , provenance_records_(std::move(provenance_records))
    , semantic_text_(std::move(semantic_text))
    , provenance_text_(std::move(provenance_text))
    , semantic_fingerprint_(fnv1a64(semantic_text_))
    , provenance_fingerprint_(fnv1a64(provenance_text_))
    , revision_(format_revision(semantic_fingerprint_))
{
}

const SyntheticDefinition* ResolvedContent::find(const ContentId& id) const noexcept
{
  if (!id.valid())
    return nullptr;
  const auto iterator = std::lower_bound(definitions_.begin(), definitions_.end(), id,
                                         [](const ResolvedDefinition& definition, const ContentId& target)
                                         { return definition_id(definition.definition) < target; });
  if (iterator == definitions_.end() || definition_id(iterator->definition) != id)
    return nullptr;
  return &iterator->definition;
}

const SyntheticTraitDefinition* ResolvedContent::find_trait(const ContentId& id) const noexcept
{
  const SyntheticDefinition* definition = find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<SyntheticTraitDefinition>(definition);
}

const SyntheticOptionDefinition* ResolvedContent::find_option(const ContentId& id) const noexcept
{
  const SyntheticDefinition* definition = find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<SyntheticOptionDefinition>(definition);
}

const DefinitionProvenance* ResolvedContent::provenance(const ContentId& id) const noexcept
{
  if (!id.valid())
    return nullptr;
  const auto iterator =
    std::lower_bound(provenance_records_.begin(), provenance_records_.end(), id,
                     [](const DefinitionProvenance& record, const ContentId& target) { return record.id < target; });
  if (iterator == provenance_records_.end() || iterator->id != id)
    return nullptr;
  return &(*iterator);
}

} // namespace ct::content
