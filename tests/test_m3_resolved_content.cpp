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

using ct::content::ContentId;
using ct::content::ContentOperation;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::DefinitionStatus;
using ct::content::DisableOperation;
using ct::content::PackageCatalog;
using ct::content::PackageDependency;
using ct::content::ResolvedContent;
using ct::content::ResolvedDefinition;
using ct::content::SyntheticDefinition;
using ct::content::SyntheticTraitDefinition;
using ct::content::SyntheticTraitOverlay;
using ct::core::ErrorCategory;
using test_m3_support::make_constraint;
using test_m3_support::make_option;
using test_m3_support::make_package;
using test_m3_support::make_package_id;
using test_m3_support::make_trait;
using test_m3_support::make_trait_id;

static_assert(!std::is_copy_constructible_v<ResolvedContent>);
static_assert(!std::is_copy_assignable_v<ResolvedContent>);
static_assert(!std::is_move_constructible_v<ResolvedContent>);
static_assert(!std::is_move_assignable_v<ResolvedContent>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().definitions()),
                             const std::vector<ResolvedDefinition>&>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().find(std::declval<const ContentId&>())),
                             const SyntheticDefinition*>);
static_assert(
  std::is_same_v<decltype(std::declval<const ResolvedContent&>().find_trait(std::declval<const ContentId&>())),
                 const SyntheticTraitDefinition*>);
static_assert(std::is_same_v<decltype(std::declval<const ResolvedContent&>().revision()), const std::string&>);

ContentProfile profile_with(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(make_package_id(root));
  return profile;
}

bool test_immutability_and_shared_ownership()
{
  std::shared_ptr<const ResolvedContent> content = test_m3_support::make_fixture_content("ownership");
  TEST_CHECK(content != nullptr);
  const std::string revision_before = content->revision();
  const std::string semantic_before = content->semantic_text();
  const std::string provenance_before = content->provenance_text();

  std::weak_ptr<const ResolvedContent> observer = content;
  TEST_CHECK(!observer.expired());
  std::shared_ptr<const ResolvedContent> second_owner = content;
  std::shared_ptr<const ResolvedContent> third_owner = second_owner;
  TEST_CHECK(content.use_count() == 3);

  const ContentId fixture_id = make_trait_id("fixture.ns", "fixture_ownership");
  const SyntheticDefinition* definition_before = content->find(fixture_id);
  TEST_CHECK(definition_before != nullptr);
  TEST_CHECK(content->find(fixture_id) == definition_before);
  const SyntheticTraitDefinition* trait_before = content->find_trait(fixture_id);
  TEST_CHECK(trait_before != nullptr);
  TEST_CHECK(trait_before->label == "ownership");

  second_owner.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(content.use_count() == 2);
  TEST_CHECK(content->revision() == revision_before);
  TEST_CHECK(content->semantic_text() == semantic_before);
  TEST_CHECK(content->provenance_text() == provenance_before);
  TEST_CHECK(content->find_trait(fixture_id) == trait_before);
  TEST_CHECK(trait_before->label == "ownership");

  // Copies of the shared pointer share one immutable object; releasing one keeps it alive.
  std::shared_ptr<const ResolvedContent> retained = third_owner;
  third_owner.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(content.get() == retained.get());
  TEST_CHECK(retained->find(fixture_id) == definition_before);
  content.reset();
  TEST_CHECK(!observer.expired());
  TEST_CHECK(retained.use_count() == 1);
  retained.reset();
  TEST_CHECK(observer.expired());
  return true;
}

bool test_independent_content_sets_and_stable_lookups()
{
  ContentPackage core = make_package("independent_core", "1.0.0", "alice", "independent.core");
  const ContentId target_id = make_trait_id("independent.core", "target");
  core.definitions = {SyntheticDefinition{make_trait("independent.core", "target", "Original", 1)}};
  ContentPackage modifier = make_package("independent_modifier", "1.0.0", "bob", "independent.modifier");
  modifier.dependencies.push_back(
    PackageDependency{make_package_id("independent_core"), make_constraint(">=1.0.0"), false});
  modifier.operations = {ContentOperation{target_id, SyntheticTraitOverlay{"Modified", 2}}};
  PackageCatalog catalog;
  TEST_OK(catalog.add(core));
  TEST_OK(catalog.add(modifier));

  std::shared_ptr<const ResolvedContent> original;
  std::shared_ptr<const ResolvedContent> modified;
  TEST_OK(ct::content::resolve_content(catalog, profile_with("original_profile", {"independent_core"}), original));
  TEST_OK(ct::content::resolve_content(catalog, profile_with("modified_profile", {"independent_modifier"}), modified));
  TEST_CHECK(original != nullptr);
  TEST_CHECK(modified != nullptr);
  TEST_CHECK(original.get() != modified.get());
  TEST_CHECK(original->revision() != modified->revision());
  TEST_CHECK(original->provenance_fingerprint() != modified->provenance_fingerprint());

  const SyntheticDefinition* original_definition = original->find(target_id);
  const SyntheticDefinition* modified_definition = modified->find(target_id);
  const SyntheticTraitDefinition* original_trait = original->find_trait(target_id);
  const SyntheticTraitDefinition* modified_trait = modified->find_trait(target_id);
  TEST_CHECK(original_definition != nullptr);
  TEST_CHECK(modified_definition != nullptr);
  TEST_CHECK(original_trait != nullptr);
  TEST_CHECK(modified_trait != nullptr);
  TEST_CHECK(original_trait->label == "Original");
  TEST_CHECK(original_trait->magnitude == 1);
  TEST_CHECK(modified_trait->label == "Modified");
  TEST_CHECK(modified_trait->magnitude == 2);
  TEST_CHECK(original_definition != modified_definition);

  // Lookup pointers remain stable and owned by their respective content set.
  TEST_CHECK(original->find(target_id) == original_definition);
  TEST_CHECK(modified->find(target_id) == modified_definition);
  const auto& original_definitions = original->definitions();
  TEST_CHECK(&original_definitions.front().definition == original_definition);
  original = nullptr;
  TEST_CHECK(modified_trait->label == "Modified");
  TEST_CHECK(modified->find(target_id) == modified_definition);

  // Two catalogs can contain the same semantic identity with different payloads.
  auto make_separate = [](std::string_view label, std::int64_t magnitude)
  {
    ContentPackage package = make_package("separate_pack", "1.0.0", "author", "separate.ns");
    package.definitions = {SyntheticDefinition{make_trait("separate.ns", "shared", std::string(label), magnitude)}};
    PackageCatalog separate_catalog;
    test_m3_support::require_ok(separate_catalog.add(package), "add separate package");
    return std::pair<PackageCatalog, ContentProfile>{std::move(separate_catalog),
                                                     profile_with("separate_profile", {"separate_pack"})};
  };
  auto first_inputs = make_separate("First", 10);
  auto second_inputs = make_separate("Second", 20);
  std::shared_ptr<const ResolvedContent> first_set;
  std::shared_ptr<const ResolvedContent> second_set;
  TEST_OK(ct::content::resolve_content(first_inputs.first, first_inputs.second, first_set));
  TEST_OK(ct::content::resolve_content(second_inputs.first, second_inputs.second, second_set));
  TEST_CHECK(first_set != nullptr);
  TEST_CHECK(second_set != nullptr);
  TEST_CHECK(first_set->revision() != second_set->revision());
  const ContentId shared_id = make_trait_id("separate.ns", "shared");
  const SyntheticTraitDefinition* first_shared = first_set->find_trait(shared_id);
  const SyntheticTraitDefinition* second_shared = second_set->find_trait(shared_id);
  TEST_CHECK(first_shared != nullptr);
  TEST_CHECK(second_shared != nullptr);
  TEST_CHECK(first_shared->label == "First");
  TEST_CHECK(first_shared->magnitude == 10);
  TEST_CHECK(second_shared->label == "Second");
  TEST_CHECK(second_shared->magnitude == 20);
  TEST_CHECK(first_set->provenance(shared_id) != nullptr);
  TEST_CHECK(second_set->provenance(shared_id) != nullptr);
  return true;
}

bool test_semantic_provenance_separation_and_equivalence()
{
  auto resolve_with_identity = [](std::string_view package_name, std::string_view contributor_name,
                                  std::string_view profile_name, std::string_view version)
  {
    ContentPackage package = make_package(package_name, version, contributor_name, "equivalent.ns");
    package.definitions = {SyntheticDefinition{make_trait("equivalent.ns", "common", "Common", 7)}};
    PackageCatalog catalog;
    test_m3_support::require_ok(catalog.add(package), "add equivalent package");
    std::shared_ptr<const ResolvedContent> content;
    test_m3_support::require_ok(
      ct::content::resolve_content(catalog, profile_with(std::string(profile_name), {package_name}), content),
      "resolve equivalent profile");
    if (content == nullptr)
      throw std::runtime_error("equivalent resolution returned null content");
    return content;
  };

  const std::shared_ptr<const ResolvedContent> first =
    resolve_with_identity("equivalent_one", "alice", "profile_one", "1.0.0");
  const std::shared_ptr<const ResolvedContent> second =
    resolve_with_identity("equivalent_two", "bob", "profile_two", "2.0.0");
  const ContentId common_id = make_trait_id("equivalent.ns", "common");

  TEST_CHECK(first->revision() == second->revision());
  TEST_CHECK(first->semantic_fingerprint() == second->semantic_fingerprint());
  TEST_CHECK(first->semantic_text() == second->semantic_text());
  TEST_CHECK(first->provenance_fingerprint() != second->provenance_fingerprint());
  TEST_CHECK(first->provenance_text() != second->provenance_text());
  TEST_CHECK(first->profile_name() == "profile_one");
  TEST_CHECK(second->profile_name() == "profile_two");

  const SyntheticTraitDefinition* first_definition = first->find_trait(common_id);
  const SyntheticTraitDefinition* second_definition = second->find_trait(common_id);
  TEST_CHECK(first_definition != nullptr);
  TEST_CHECK(second_definition != nullptr);
  TEST_CHECK(*first_definition == *second_definition);

  const auto* first_provenance = first->provenance(common_id);
  const auto* second_provenance = second->provenance(common_id);
  TEST_CHECK(first_provenance != nullptr);
  TEST_CHECK(second_provenance != nullptr);
  TEST_CHECK(first_provenance->status == DefinitionStatus::resolved);
  TEST_CHECK(second_provenance->status == DefinitionStatus::resolved);
  TEST_CHECK(first_provenance->history.size() == 1u);
  TEST_CHECK(second_provenance->history.size() == 1u);
  TEST_CHECK(first_provenance->history[0].contributor != second_provenance->history[0].contributor);
  TEST_CHECK(first_provenance->history[0].package != second_provenance->history[0].package);
  TEST_CHECK(first_provenance->history[0].version != second_provenance->history[0].version);
  return true;
}

bool test_reference_access_and_failed_resolution_publication()
{
  ContentPackage package = make_package("reference_set", "1.0.0", "alice", "reference.set");
  package.definitions = {
    SyntheticDefinition{make_trait("reference.set", "target", "Target", 3)},
    SyntheticDefinition{make_option("reference.set", "holder", "Holder", 4,
                                    test_m3_support::make_trait_reference("reference.set", "target"))}};
  PackageCatalog catalog;
  TEST_OK(catalog.add(package));
  const std::size_t catalog_size = catalog.size();
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(ct::content::resolve_content(catalog, profile_with("reference_profile", {"reference_set"}), content));
  TEST_CHECK(content != nullptr);
  const ContentId holder_id = test_m3_support::make_option_id("reference.set", "holder");
  const ContentId target_id = make_trait_id("reference.set", "target");
  const auto* holder = content->find_option(holder_id);
  TEST_CHECK(holder != nullptr);
  TEST_CHECK(holder->trait.has_value());
  TEST_CHECK(holder->trait->target == target_id);
  TEST_CHECK(content->find_trait(holder->trait->target) != nullptr);
  TEST_CHECK(content->find_trait(holder->trait->target) == content->find_trait(target_id));
  TEST_CHECK(content->find_option(target_id) == nullptr);
  TEST_CHECK(content->find_trait(holder_id) == nullptr);
  TEST_CHECK(content->provenance(holder_id) != nullptr);
  TEST_CHECK(content->provenance(target_id) != nullptr);

  // A failed resolution leaves an existing published result and the catalog untouched.
  const std::shared_ptr<const ResolvedContent> published = content;
  const std::string revision_before = content->revision();
  const std::string semantic_before = content->semantic_text();
  const std::string provenance_before = content->provenance_text();
  const auto failed =
    ct::content::resolve_content(catalog, profile_with("failed_profile", {"absent_package"}), content);
  TEST_ERROR(failed, ErrorCategory::validation, "content.missing_dependency");
  TEST_CHECK(content == published);
  TEST_CHECK(content->revision() == revision_before);
  TEST_CHECK(content->semantic_text() == semantic_before);
  TEST_CHECK(content->provenance_text() == provenance_before);
  TEST_CHECK(catalog.size() == catalog_size);

  std::shared_ptr<const ResolvedContent> fresh;
  const auto failed_fresh = ct::content::resolve_content(catalog, ContentProfile{"bad name", {package.id}}, fresh);
  TEST_ERROR(failed_fresh, ErrorCategory::validation, "content.invalid_profile");
  TEST_CHECK(fresh == nullptr);
  return true;
}

bool test_empty_resolved_content_and_availability()
{
  ContentPackage package = make_package("availability_pack", "1.0.0", "alice", "availability.ns");
  const ContentId target_id = make_trait_id("availability.ns", "target");
  package.definitions = {SyntheticDefinition{make_trait("availability.ns", "target", "Target", 1)}};
  ContentPackage disable_pack = make_package("availability_disable", "1.0.0", "bob", "availability.off");
  disable_pack.dependencies.push_back(
    PackageDependency{make_package_id("availability_pack"), make_constraint(">=1.0.0"), false});
  disable_pack.operations = {ContentOperation{target_id, DisableOperation{}}};
  PackageCatalog catalog;
  TEST_OK(catalog.add(package));
  TEST_OK(catalog.add(disable_pack));

  std::shared_ptr<const ResolvedContent> empty;
  TEST_OK(ct::content::resolve_content(catalog, profile_with("empty", {}), empty));
  TEST_CHECK(empty != nullptr);
  TEST_CHECK(empty->definition_count() == 0u);
  TEST_CHECK(empty->definitions().empty());
  TEST_CHECK(empty->packages().empty());
  TEST_CHECK(empty->provenance_records().empty());
  TEST_CHECK(empty->find(target_id) == nullptr);
  TEST_CHECK(empty->find(ContentId{}) == nullptr);
  TEST_CHECK(empty->provenance(target_id) == nullptr);
  TEST_CHECK(empty->revision().starts_with("ct-content-v1-"));
  TEST_CHECK(empty->semantic_fingerprint() != 0u);
  TEST_CHECK(empty->semantic_text() == "ct-content-semantic-v1\ndefinitions=0\n");
  TEST_CHECK(empty->provenance_text().find("profile=empty") != std::string::npos);
  TEST_CHECK(empty->provenance_text().find("packages=0") != std::string::npos);

  std::shared_ptr<const ResolvedContent> inactive;
  TEST_OK(ct::content::resolve_content(catalog, profile_with("inactive", {"availability_disable"}), inactive));
  TEST_CHECK(inactive != nullptr);
  TEST_CHECK(inactive->definition_count() == 0u);
  TEST_CHECK(inactive->find(target_id) == nullptr);
  TEST_CHECK(inactive->find_trait(target_id) == nullptr);
  TEST_CHECK(inactive->provenance_records().size() == 1u);
  const auto* record = inactive->provenance(target_id);
  TEST_CHECK(record != nullptr);
  TEST_CHECK(record->status == DefinitionStatus::disabled);
  TEST_CHECK(record->history.size() == 2u);
  TEST_CHECK(inactive->revision() == empty->revision());
  TEST_CHECK(inactive->semantic_text() == empty->semantic_text());
  TEST_CHECK(inactive->provenance_fingerprint() != empty->provenance_fingerprint());
  return true;
}

} // namespace

int main()
{
  if (!test_immutability_and_shared_ownership())
    return 1;
  if (!test_independent_content_sets_and_stable_lookups())
    return 2;
  if (!test_semantic_provenance_separation_and_equivalence())
    return 3;
  if (!test_reference_access_and_failed_resolution_publication())
    return 4;
  if (!test_empty_resolved_content_and_availability())
    return 5;
  return 0;
}
