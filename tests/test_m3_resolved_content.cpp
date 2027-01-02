#include "test_m3_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/composition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{

using CT::Content::ContentDefinition;
using CT::Content::ContentID;
using CT::Content::ContentOperation;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::DefinitionStatus;
using CT::Content::DisableOperation;
using CT::Content::PackageCatalog;
using CT::Content::PackageDependency;
using CT::Content::ResolvedContent;
using CT::Content::ResolvedDefinition;
using CT::Content::SyntheticTraitDefinition;
using CT::Content::SyntheticTraitOverlay;
using CT::Core::ErrorCategory;
using TestM3Support::MakeConstraint;
using TestM3Support::MakeOption;
using TestM3Support::MakePackage;
using TestM3Support::MakePackageID;
using TestM3Support::MakeTrait;
using TestM3Support::MakeTraitID;

static_assert(!std::is_copy_constructible_v<ResolvedContent>);
static_assert(!std::is_copy_assignable_v<ResolvedContent>);
static_assert(!std::is_move_constructible_v<ResolvedContent>);
static_assert(!std::is_move_assignable_v<ResolvedContent>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().Definitions()),
                             const std::vector<ResolvedDefinition>&>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().Find(std::declval<const ContentID&>())),
                             const ContentDefinition*>);
static_assert(
  std::is_same_v<decltype(std::declval<const ResolvedContent&>().FindTrait(std::declval<const ContentID&>())),
                 const SyntheticTraitDefinition*>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().Revision()), const std::string&>);

ContentProfile ProfileWith(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(MakePackageID(root));
  return profile;
}

bool TestImmutabilityAndSharedOwnership()
{
  std::shared_ptr<const ResolvedContent> content = TestM3Support::MakeFixtureContent("ownership");
  TEST_CHECK(content != nullptr);
  const std::string revisionBefore = content->Revision();
  const std::string semanticBefore = content->SemanticText();
  const std::string provenanceBefore = content->ProvenanceText();

  std::weak_ptr<const ResolvedContent> observer = content;
  TEST_CHECK(!observer.expired());
  std::shared_ptr<const ResolvedContent> secondOwner = content;
  std::shared_ptr<const ResolvedContent> thirdOwner = secondOwner;
  TEST_CHECK(content.use_count() == 3);

  const ContentID fixtureID = MakeTraitID("fixture.ns", "fixture_ownership");
  const ContentDefinition* definitionBefore = content->Find(fixtureID);
  TEST_CHECK(definitionBefore != nullptr);
  TEST_CHECK(content->Find(fixtureID) == definitionBefore);
  const SyntheticTraitDefinition* traitBefore = content->FindTrait(fixtureID);
  TEST_CHECK(traitBefore != nullptr);
  TEST_CHECK(traitBefore->label == "ownership");

  secondOwner.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(content.use_count() == 2);
  TEST_CHECK(content->Revision() == revisionBefore);
  TEST_CHECK(content->SemanticText() == semanticBefore);
  TEST_CHECK(content->ProvenanceText() == provenanceBefore);
  TEST_CHECK(content->FindTrait(fixtureID) == traitBefore);
  TEST_CHECK(traitBefore->label == "ownership");

  // Copies of the shared pointer share one immutable object; releasing one keeps it alive.
  std::shared_ptr<const ResolvedContent> retained = thirdOwner;
  thirdOwner.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(content.get() == retained.get());
  TEST_CHECK(retained->Find(fixtureID) == definitionBefore);
  content.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(retained.use_count() == 1);
  retained.reset();
  TEST_CHECK(observer.expired());
  return true;
}

bool TestIndependentContentSetsAndStableLookups()
{
  ContentPackage core = MakePackage("independent_core", "1.0.0", "alice", "independent.core");
  const ContentID targetID = MakeTraitID("independent.core", "target");
  core.definitions = {ContentDefinition{MakeTrait("independent.core", "target", "Original", 1)}};
  ContentPackage modifier = MakePackage("independent_modifier", "1.0.0", "bob", "independent.modifier");
  modifier.dependencies.push_back(
    PackageDependency{MakePackageID("independent_core"), MakeConstraint(">=1.0.0"), false});
  modifier.operations = {ContentOperation{targetID, SyntheticTraitOverlay{"Modified", 2}}};
  PackageCatalog catalog;
  TEST_OK(catalog.Add(core));
  TEST_OK(catalog.Add(modifier));

  std::shared_ptr<const ResolvedContent> original;
  std::shared_ptr<const ResolvedContent> modified;
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("original_profile", {"independent_core"}), original));
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("modified_profile", {"independent_modifier"}), modified));
  TEST_CHECK(original != nullptr);
  TEST_CHECK(modified != nullptr);
  TEST_CHECK(original.get() != modified.get());
  TEST_CHECK(original->Revision() != modified->Revision());
  TEST_CHECK(original->ProvenanceFingerprint() != modified->ProvenanceFingerprint());

  const ContentDefinition* originalDefinition = original->Find(targetID);
  const ContentDefinition* modifiedDefinition = modified->Find(targetID);
  const SyntheticTraitDefinition* originalTrait = original->FindTrait(targetID);
  const SyntheticTraitDefinition* modifiedTrait = modified->FindTrait(targetID);
  TEST_CHECK(originalDefinition != nullptr);
  TEST_CHECK(modifiedDefinition != nullptr);
  TEST_CHECK(originalTrait != nullptr);
  TEST_CHECK(modifiedTrait != nullptr);
  TEST_CHECK(originalTrait->label == "Original");
  TEST_CHECK(originalTrait->magnitude == 1);
  TEST_CHECK(modifiedTrait->label == "Modified");
  TEST_CHECK(modifiedTrait->magnitude == 2);
  TEST_CHECK(originalDefinition != modifiedDefinition);

  // Lookup pointers remain stable and owned by their respective content set.
  TEST_CHECK(original->Find(targetID) == originalDefinition);
  TEST_CHECK(modified->Find(targetID) == modifiedDefinition);
  const auto& originalDefinitions = original->Definitions();
  TEST_CHECK(&originalDefinitions.front().definition == originalDefinition);
  original = nullptr;
  TEST_CHECK(modifiedTrait->label == "Modified");
  TEST_CHECK(modified->Find(targetID) == modifiedDefinition);

  // Two catalogs can contain the same semantic identity with different payloads.
  auto makeSeparate = [](std::string_view label, std::int64_t magnitude)
  {
    ContentPackage package = MakePackage("separate_pack", "1.0.0", "author", "separate.ns");
    package.definitions = {ContentDefinition{MakeTrait("separate.ns", "shared", std::string(label), magnitude)}};
    PackageCatalog separateCatalog;
    TestM3Support::RequireOk(separateCatalog.Add(package), "add separate package");
    return std::pair<PackageCatalog, ContentProfile>{std::move(separateCatalog),
                                                     ProfileWith("separate_profile", {"separate_pack"})};
  };
  auto firstInputs = makeSeparate("First", 10);
  auto secondInputs = makeSeparate("Second", 20);
  std::shared_ptr<const ResolvedContent> firstSet;
  std::shared_ptr<const ResolvedContent> secondSet;
  TEST_OK(CT::Content::ResolveContent(firstInputs.first, firstInputs.second, firstSet));
  TEST_OK(CT::Content::ResolveContent(secondInputs.first, secondInputs.second, secondSet));
  TEST_CHECK(firstSet != nullptr);
  TEST_CHECK(secondSet != nullptr);
  TEST_CHECK(firstSet->Revision() != secondSet->Revision());
  const ContentID sharedID = MakeTraitID("separate.ns", "shared");
  const SyntheticTraitDefinition* firstShared = firstSet->FindTrait(sharedID);
  const SyntheticTraitDefinition* secondShared = secondSet->FindTrait(sharedID);
  TEST_CHECK(firstShared != nullptr);
  TEST_CHECK(secondShared != nullptr);
  TEST_CHECK(firstShared->label == "First");
  TEST_CHECK(firstShared->magnitude == 10);
  TEST_CHECK(secondShared->label == "Second");
  TEST_CHECK(secondShared->magnitude == 20);
  TEST_CHECK(firstSet->Provenance(sharedID) != nullptr);
  TEST_CHECK(secondSet->Provenance(sharedID) != nullptr);
  return true;
}

bool TestSemanticProvenanceSeparationAndEquivalence()
{
  auto resolveWithIdentity = [](std::string_view packageName, std::string_view contributorName,
                                std::string_view profileName, std::string_view version)
  {
    ContentPackage package = MakePackage(packageName, version, contributorName, "equivalent.ns");
    package.definitions = {ContentDefinition{MakeTrait("equivalent.ns", "common", "Common", 7)}};
    PackageCatalog catalog;
    TestM3Support::RequireOk(catalog.Add(package), "add equivalent package");
    std::shared_ptr<const ResolvedContent> content;
    TestM3Support::RequireOk(
      CT::Content::ResolveContent(catalog, ProfileWith(std::string(profileName), {packageName}), content),
      "resolve equivalent profile");
    if (content == nullptr)
      throw std::runtime_error("equivalent resolution returned null content");
    return content;
  };

  const std::shared_ptr<const ResolvedContent> first =
    resolveWithIdentity("equivalent_one", "alice", "profile_one", "1.0.0");
  const std::shared_ptr<const ResolvedContent> second =
    resolveWithIdentity("equivalent_two", "bob", "profile_two", "2.0.0");
  const ContentID commonID = MakeTraitID("equivalent.ns", "common");

  TEST_CHECK(first->Revision() == second->Revision());
  TEST_CHECK(first->SemanticFingerprint() == second->SemanticFingerprint());
  TEST_CHECK(first->SemanticText() == second->SemanticText());
  TEST_CHECK(first->ProvenanceFingerprint() != second->ProvenanceFingerprint());
  TEST_CHECK(first->ProvenanceText() != second->ProvenanceText());
  TEST_CHECK(first->ProfileName() == "profile_one");
  TEST_CHECK(second->ProfileName() == "profile_two");

  const SyntheticTraitDefinition* firstDefinition = first->FindTrait(commonID);
  const SyntheticTraitDefinition* secondDefinition = second->FindTrait(commonID);
  TEST_CHECK(firstDefinition != nullptr);
  TEST_CHECK(secondDefinition != nullptr);
  TEST_CHECK(*firstDefinition == *secondDefinition);

  const auto* firstProvenance = first->Provenance(commonID);
  const auto* secondProvenance = second->Provenance(commonID);
  TEST_CHECK(firstProvenance != nullptr);
  TEST_CHECK(secondProvenance != nullptr);
  TEST_CHECK(firstProvenance->status == DefinitionStatus::Resolved);
  TEST_CHECK(secondProvenance->status == DefinitionStatus::Resolved);
  TEST_CHECK(firstProvenance->history.size() == 1u);
  TEST_CHECK(secondProvenance->history.size() == 1u);
  TEST_CHECK(firstProvenance->history[0].contributor != secondProvenance->history[0].contributor);
  TEST_CHECK(firstProvenance->history[0].package != secondProvenance->history[0].package);
  TEST_CHECK(firstProvenance->history[0].version != secondProvenance->history[0].version);
  return true;
}

bool TestReferenceAccessAndFailedResolutionPublication()
{
  ContentPackage package = MakePackage("reference_set", "1.0.0", "alice", "reference.set");
  package.definitions = {ContentDefinition{MakeTrait("reference.set", "target", "Target", 3)},
                         ContentDefinition{MakeOption("reference.set", "holder", "Holder", 4,
                                                      TestM3Support::MakeTraitReference("reference.set", "target"))}};
  PackageCatalog catalog;
  TEST_OK(catalog.Add(package));
  const std::size_t catalogSize = catalog.Size();
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("reference_profile", {"reference_set"}), content));
  TEST_CHECK(content != nullptr);
  const ContentID holderID = TestM3Support::MakeOptionID("reference.set", "holder");
  const ContentID targetID = MakeTraitID("reference.set", "target");
  const auto* holder = content->FindOption(holderID);
  TEST_CHECK(holder != nullptr);
  TEST_CHECK(holder->trait.has_value());
  TEST_CHECK(holder->trait->target == targetID);
  TEST_CHECK(content->FindTrait(holder->trait->target) != nullptr);
  TEST_CHECK(content->FindTrait(holder->trait->target) == content->FindTrait(targetID));
  TEST_CHECK(content->FindOption(targetID) == nullptr);
  TEST_CHECK(content->FindTrait(holderID) == nullptr);
  TEST_CHECK(content->Provenance(holderID) != nullptr);
  TEST_CHECK(content->Provenance(targetID) != nullptr);

  // A failed resolution leaves an existing published result and the catalog untouched.
  const std::shared_ptr<const ResolvedContent> published = content;
  const std::string revisionBefore = content->Revision();
  const std::string semanticBefore = content->SemanticText();
  const std::string provenanceBefore = content->ProvenanceText();
  const auto failed = CT::Content::ResolveContent(catalog, ProfileWith("failed_profile", {"absent_package"}), content);
  TEST_ERROR(failed, ErrorCategory::Validation, "content.missing_dependency");
  TEST_CHECK(content == published);
  TEST_CHECK(content->Revision() == revisionBefore);
  TEST_CHECK(content->SemanticText() == semanticBefore);
  TEST_CHECK(content->ProvenanceText() == provenanceBefore);
  TEST_CHECK(catalog.Size() == catalogSize);

  std::shared_ptr<const ResolvedContent> fresh;
  const auto failedFresh = CT::Content::ResolveContent(catalog, ContentProfile{"bad name", {package.id}}, fresh);
  TEST_ERROR(failedFresh, ErrorCategory::Validation, "content.invalid_profile");
  TEST_CHECK(fresh == nullptr);
  return true;
}

bool TestEmptyResolvedContentAndAvailability()
{
  ContentPackage package = MakePackage("availability_pack", "1.0.0", "alice", "availability.ns");
  const ContentID targetID = MakeTraitID("availability.ns", "target");
  package.definitions = {ContentDefinition{MakeTrait("availability.ns", "target", "Target", 1)}};
  ContentPackage disablePack = MakePackage("availability_disable", "1.0.0", "bob", "availability.off");
  disablePack.dependencies.push_back(
    PackageDependency{MakePackageID("availability_pack"), MakeConstraint(">=1.0.0"), false});
  disablePack.operations = {ContentOperation{targetID, DisableOperation{}}};
  PackageCatalog catalog;
  TEST_OK(catalog.Add(package));
  TEST_OK(catalog.Add(disablePack));

  std::shared_ptr<const ResolvedContent> empty;
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("empty", {}), empty));
  TEST_CHECK(empty != nullptr);
  TEST_CHECK(empty->DefinitionCount() == 0u);
  TEST_CHECK(empty->Definitions().empty());
  TEST_CHECK(empty->Packages().empty());
  TEST_CHECK(empty->ProvenanceRecords().empty());
  TEST_CHECK(empty->Find(targetID) == nullptr);
  TEST_CHECK(empty->Find(ContentID{}) == nullptr);
  TEST_CHECK(empty->Provenance(targetID) == nullptr);
  TEST_CHECK(empty->Revision().starts_with("ct-content-v1-"));
  TEST_CHECK(empty->SemanticFingerprint() != 0u);
  TEST_CHECK(empty->SemanticText() == "ct-content-semantic-v1\ndefinitions=0\n");
  TEST_CHECK(empty->ProvenanceText().find("profile=empty") != std::string::npos);
  TEST_CHECK(empty->ProvenanceText().find("packages=0") != std::string::npos);

  std::shared_ptr<const ResolvedContent> inactive;
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("inactive", {"availability_disable"}), inactive));
  TEST_CHECK(inactive != nullptr);
  TEST_CHECK(inactive->DefinitionCount() == 0u);
  TEST_CHECK(inactive->Find(targetID) == nullptr);
  TEST_CHECK(inactive->FindTrait(targetID) == nullptr);
  TEST_CHECK(inactive->ProvenanceRecords().size() == 1u);
  const auto* record = inactive->Provenance(targetID);
  TEST_CHECK(record != nullptr);
  TEST_CHECK(record->status == DefinitionStatus::Disabled);
  TEST_CHECK(record->history.size() == 2u);
  TEST_CHECK(inactive->Revision() == empty->Revision());
  TEST_CHECK(inactive->SemanticText() == empty->SemanticText());
  TEST_CHECK(inactive->ProvenanceFingerprint() != empty->ProvenanceFingerprint());
  return true;
}

} // namespace

int main()
{
  if (!TestImmutabilityAndSharedOwnership())
    return 1;
  if (!TestIndependentContentSetsAndStableLookups())
    return 2;
  if (!TestSemanticProvenanceSeparationAndEquivalence())
    return 3;
  if (!TestReferenceAccessAndFailedResolutionPublication())
    return 4;
  if (!TestEmptyResolvedContentAndAvailability())
    return 5;
  return 0;
}
