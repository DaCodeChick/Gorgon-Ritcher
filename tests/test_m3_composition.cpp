#include "test_m3_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/composition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::content::CompositionHistoryOperation;
using ct::content::ContentId;
using ct::content::ContentOperation;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::ContentReference;
using ct::content::DefinitionStatus;
using ct::content::DisableOperation;
using ct::content::PackageCatalog;
using ct::content::PackageDependency;
using ct::content::RemoveOperation;
using ct::content::ResolvedContent;
using ct::content::SourceOrigin;
using ct::content::SyntheticDefinition;
using ct::content::SyntheticOptionDefinition;
using ct::content::SyntheticOptionOverlay;
using ct::content::SyntheticOptionReplacement;
using ct::content::SyntheticTraitDefinition;
using ct::content::SyntheticTraitOverlay;
using ct::content::SyntheticTraitReplacement;
using ct::core::ErrorCategory;
using test_m3_support::make_constraint;
using test_m3_support::make_contributor;
using test_m3_support::make_option;
using test_m3_support::make_option_id;
using test_m3_support::make_package;
using test_m3_support::make_package_id;
using test_m3_support::make_trait;
using test_m3_support::make_trait_id;
using test_m3_support::make_trait_reference;

ContentProfile profile_with(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(make_package_id(root));
  return profile;
}

bool test_explicit_add_replace_overlay_disable_remove()
{
  ContentPackage core = make_package("core_pack", "1.0.0", "alice", "demo.core");
  core.definitions = {
    SyntheticDefinition{make_trait("demo.core", "ember", "Ember", 10)},
    SyntheticDefinition{make_option("demo.core", "strike", "Strike", 5, make_trait_reference("demo.core", "ember"))},
    SyntheticDefinition{make_trait("demo.core", "guard", "Guard", 4)}};

  ContentPackage mods = make_package("mods_pack", "1.1.0", "bob", "demo.mods");
  mods.dependencies.push_back(PackageDependency{make_package_id("core_pack"), make_constraint(">=1.0.0"), false});
  mods.definitions = {SyntheticDefinition{make_trait("demo.mods", "added", "Added", 2)}};
  mods.operations = {
    ContentOperation{make_trait_id("demo.core", "ember"), SyntheticTraitOverlay{"Ember Overlay", std::nullopt}},
    ContentOperation{make_option_id("demo.core", "strike"),
                     SyntheticOptionReplacement{"Strike Replaced", 9, make_trait_reference("demo.core", "guard")}}};

  ContentPackage polish = make_package("polish_pack", "1.0.0", "bob", "demo.polish");
  polish.dependencies.push_back(PackageDependency{make_package_id("mods_pack"), make_constraint(">=1.1.0"), false});
  polish.operations = {
    ContentOperation{make_trait_id("demo.core", "ember"), SyntheticTraitOverlay{std::nullopt, 99}},
    ContentOperation{make_option_id("demo.core", "strike"),
                     SyntheticOptionOverlay{std::nullopt, std::nullopt, std::nullopt, true}},
    ContentOperation{make_trait_id("demo.mods", "added"), SyntheticTraitReplacement{"Added Replaced", 3}}};

  PackageCatalog catalog;
  TEST_OK(catalog.add(core));
  TEST_OK(catalog.add(mods));
  TEST_OK(catalog.add(polish));
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(ct::content::resolve_content(catalog, profile_with("composition_demo", {"polish_pack"}), content));
  TEST_CHECK(content != nullptr);
  TEST_CHECK(content->packages().size() == 3u);
  TEST_CHECK(content->packages()[0].id == make_package_id("core_pack"));
  TEST_CHECK(content->packages()[1].id == make_package_id("mods_pack"));
  TEST_CHECK(content->packages()[2].id == make_package_id("polish_pack"));
  TEST_CHECK(content->definition_count() == 4u);

  const ContentId strike_id = make_option_id("demo.core", "strike");
  const ContentId ember_id = make_trait_id("demo.core", "ember");
  const ContentId guard_id = make_trait_id("demo.core", "guard");
  const ContentId added_id = make_trait_id("demo.mods", "added");
  const std::vector<ContentId> expected_order{strike_id, ember_id, guard_id, added_id};
  for (std::size_t index = 0; index < expected_order.size(); ++index)
    TEST_CHECK(ct::content::definition_id(content->definitions()[index].definition) == expected_order[index]);

  const SyntheticTraitDefinition* ember = content->find_trait(ember_id);
  TEST_CHECK(ember != nullptr);
  TEST_CHECK(ember->label == "Ember Overlay");
  TEST_CHECK(ember->magnitude == 99);
  const SyntheticOptionDefinition* strike = content->find_option(strike_id);
  TEST_CHECK(strike != nullptr);
  TEST_CHECK(strike->label == "Strike Replaced");
  TEST_CHECK(strike->value == 9);
  TEST_CHECK(!strike->trait.has_value());
  const SyntheticTraitDefinition* guard = content->find_trait(guard_id);
  TEST_CHECK(guard != nullptr);
  TEST_CHECK(guard->label == "Guard");
  TEST_CHECK(guard->magnitude == 4);
  const SyntheticTraitDefinition* added = content->find_trait(added_id);
  TEST_CHECK(added != nullptr);
  TEST_CHECK(added->label == "Added Replaced");
  TEST_CHECK(added->magnitude == 3);

  const auto* ember_provenance = content->provenance(ember_id);
  TEST_CHECK(ember_provenance != nullptr);
  TEST_CHECK(ember_provenance->history.size() == 3u);
  TEST_CHECK(ember_provenance->history[0].operation == CompositionHistoryOperation::add);
  TEST_CHECK(ember_provenance->history[0].contributor == make_contributor("alice"));
  TEST_CHECK(ember_provenance->history[0].package == make_package_id("core_pack"));
  TEST_CHECK(ember_provenance->history[0].version == test_m3_support::make_version("1.0.0"));
  TEST_CHECK(ember_provenance->history[1].operation == CompositionHistoryOperation::overlay);
  TEST_CHECK(ember_provenance->history[1].contributor == make_contributor("bob"));
  TEST_CHECK(ember_provenance->history[1].package == make_package_id("mods_pack"));
  TEST_CHECK(ember_provenance->history[1].version == test_m3_support::make_version("1.1.0"));
  TEST_CHECK(ember_provenance->history[2].operation == CompositionHistoryOperation::overlay);
  TEST_CHECK(ember_provenance->history[2].contributor == make_contributor("bob"));
  TEST_CHECK(ember_provenance->history[2].package == make_package_id("polish_pack"));

  const auto* strike_provenance = content->provenance(strike_id);
  TEST_CHECK(strike_provenance != nullptr);
  TEST_CHECK(strike_provenance->history.size() == 3u);
  TEST_CHECK(strike_provenance->history[1].operation == CompositionHistoryOperation::replace);
  TEST_CHECK(strike_provenance->history[1].package == make_package_id("mods_pack"));
  TEST_CHECK(strike_provenance->history[2].operation == CompositionHistoryOperation::overlay);
  TEST_CHECK(strike_provenance->history[2].package == make_package_id("polish_pack"));

  const auto* added_provenance = content->provenance(added_id);
  TEST_CHECK(added_provenance != nullptr);
  TEST_CHECK(added_provenance->history.size() == 2u);
  TEST_CHECK(added_provenance->history[0].operation == CompositionHistoryOperation::add);
  TEST_CHECK(added_provenance->history[0].contributor == make_contributor("bob"));
  TEST_CHECK(added_provenance->history[1].operation == CompositionHistoryOperation::replace);
  TEST_CHECK(added_provenance->history[1].contributor == make_contributor("bob"));

  // Disable/remove produce inactive provenance records and remove resolved definitions.
  ContentPackage disable_pack = make_package("disable_pack", "1.0.0", "carol", "demo.disable");
  disable_pack.dependencies.push_back(
    PackageDependency{make_package_id("core_pack"), make_constraint(">=1.0.0"), false});
  disable_pack.operations = {ContentOperation{make_trait_id("demo.core", "guard"), RemoveOperation{}},
                             ContentOperation{make_option_id("demo.core", "strike"), DisableOperation{}}};
  PackageCatalog inactive_catalog;
  TEST_OK(inactive_catalog.add(core));
  TEST_OK(inactive_catalog.add(disable_pack));
  std::shared_ptr<const ResolvedContent> inactive;
  TEST_OK(ct::content::resolve_content(inactive_catalog, profile_with("inactive_profile", {"disable_pack"}), inactive));
  TEST_CHECK(inactive != nullptr);
  TEST_CHECK(inactive->definition_count() == 1u);
  TEST_CHECK(inactive->find(guard_id) == nullptr);
  TEST_CHECK(inactive->find(strike_id) == nullptr);
  TEST_CHECK(inactive->find_trait(ember_id) != nullptr);
  TEST_CHECK(inactive->provenance_records().size() == 3u);
  const auto* guard_record = inactive->provenance(guard_id);
  TEST_CHECK(guard_record != nullptr);
  TEST_CHECK(guard_record->status == DefinitionStatus::removed);
  TEST_CHECK(guard_record->history.size() == 2u);
  TEST_CHECK(guard_record->history[1].operation == CompositionHistoryOperation::remove);
  const auto* strike_record = inactive->provenance(strike_id);
  TEST_CHECK(strike_record != nullptr);
  TEST_CHECK(strike_record->status == DefinitionStatus::disabled);
  TEST_CHECK(strike_record->history[1].operation == CompositionHistoryOperation::disable);
  TEST_CHECK(inactive->provenance_text().find("status=removed") != std::string::npos);
  TEST_CHECK(inactive->provenance_text().find("status=disabled") != std::string::npos);
  TEST_CHECK(inactive->semantic_text().find("demo.core:synthetic.option/strike") == std::string::npos);
  return true;
}

bool test_ordered_modifiers_and_conflict_detection()
{
  ContentPackage core = make_package("conflict_core", "1.0.0", "alice", "conflict.base");
  const ContentId target_id = make_trait_id("conflict.base", "target");
  core.definitions = {SyntheticDefinition{make_trait("conflict.base", "target", "Base", 1)}};

  ContentPackage mod_a = make_package("conflict_a", "1.0.0", "charlie", "conflict.a");
  mod_a.dependencies.push_back(PackageDependency{make_package_id("conflict_core"), make_constraint(">=1.0.0"), false});
  mod_a.operations = {ContentOperation{target_id, SyntheticTraitOverlay{"From A", std::nullopt}}};

  ContentPackage mod_b = make_package("conflict_b", "1.0.0", "dana", "conflict.b");
  mod_b.dependencies.push_back(PackageDependency{make_package_id("conflict_core"), make_constraint(">=1.0.0"), false});
  mod_b.operations = {ContentOperation{target_id, SyntheticTraitReplacement{"From B", 9}}};

  PackageCatalog conflict_catalog;
  TEST_OK(conflict_catalog.add(core));
  TEST_OK(conflict_catalog.add(mod_a));
  TEST_OK(conflict_catalog.add(mod_b));

  std::shared_ptr<const ResolvedContent> existing;
  TEST_OK(ct::content::resolve_content(conflict_catalog, profile_with("core_profile", {"conflict_core"}), existing));
  const std::shared_ptr<const ResolvedContent> existing_pointer = existing;
  const std::string existing_revision = existing->revision();
  const std::string existing_trace = existing->provenance_text();

  const auto conflict_status = ct::content::resolve_content(
    conflict_catalog, profile_with("conflict_profile", {"conflict_a", "conflict_b"}), existing);
  TEST_ERROR_MESSAGE(conflict_status, ErrorCategory::validation, "content.composition_conflict",
                     "conflict.base:synthetic.trait/target");
  const std::string& conflict_message = conflict_status.diagnostics().front().message;
  TEST_CHECK(conflict_message.find("conflict_a") != std::string::npos);
  TEST_CHECK(conflict_message.find("conflict_b") != std::string::npos);
  TEST_CHECK(conflict_message.find("charlie") != std::string::npos);
  TEST_CHECK(conflict_message.find("dana") != std::string::npos);
  TEST_CHECK(conflict_message.find("overlay") != std::string::npos);
  TEST_CHECK(conflict_message.find("replace") != std::string::npos);
  TEST_CHECK(existing == existing_pointer);
  TEST_CHECK(existing->revision() == existing_revision);
  TEST_CHECK(existing->provenance_text() == existing_trace);

  const auto conflict_again = ct::content::resolve_content(
    conflict_catalog, profile_with("conflict_profile", {"conflict_b", "conflict_a"}), existing);
  TEST_ERROR(conflict_again, ErrorCategory::validation, "content.composition_conflict");
  TEST_CHECK(conflict_again.diagnostics().front().message == conflict_message);
  TEST_CHECK(existing == existing_pointer);

  // A dependency chain gives explicit ordering and is accepted with full attribution.
  ContentPackage ordered_a = make_package("ordered_a", "1.0.0", "charlie", "ordered.a");
  ordered_a.dependencies.push_back(
    PackageDependency{make_package_id("conflict_core"), make_constraint(">=1.0.0"), false});
  ordered_a.operations = {ContentOperation{target_id, SyntheticTraitOverlay{"First", std::nullopt}}};
  ContentPackage ordered_b = make_package("ordered_b", "1.0.0", "dana", "ordered.b");
  ordered_b.dependencies.push_back(PackageDependency{make_package_id("ordered_a"), make_constraint(">=1.0.0"), false});
  ordered_b.operations = {ContentOperation{target_id, SyntheticTraitOverlay{std::nullopt, 42}}};
  ContentPackage ordered_c = make_package("ordered_c", "1.0.0", "erin", "ordered.c");
  ordered_c.dependencies.push_back(PackageDependency{make_package_id("ordered_b"), make_constraint(">=1.0.0"), false});
  ordered_c.operations = {ContentOperation{target_id, SyntheticTraitOverlay{"Third", std::nullopt}}};
  PackageCatalog ordered_catalog;
  TEST_OK(ordered_catalog.add(core));
  TEST_OK(ordered_catalog.add(ordered_a));
  TEST_OK(ordered_catalog.add(ordered_b));
  TEST_OK(ordered_catalog.add(ordered_c));
  std::shared_ptr<const ResolvedContent> ordered;
  TEST_OK(ct::content::resolve_content(ordered_catalog, profile_with("ordered_profile", {"ordered_c"}), ordered));
  TEST_CHECK(ordered != nullptr);
  TEST_CHECK(ordered->packages().size() == 4u);
  TEST_CHECK(ordered->packages()[0].id == make_package_id("conflict_core"));
  TEST_CHECK(ordered->packages()[1].id == make_package_id("ordered_a"));
  TEST_CHECK(ordered->packages()[2].id == make_package_id("ordered_b"));
  TEST_CHECK(ordered->packages()[3].id == make_package_id("ordered_c"));
  const SyntheticTraitDefinition* resolved_target = ordered->find_trait(target_id);
  TEST_CHECK(resolved_target != nullptr);
  TEST_CHECK(resolved_target->label == "Third");
  TEST_CHECK(resolved_target->magnitude == 42);
  const auto* ordered_provenance = ordered->provenance(target_id);
  TEST_CHECK(ordered_provenance != nullptr);
  TEST_CHECK(ordered_provenance->history.size() == 4u);
  TEST_CHECK(ordered_provenance->history[0].contributor == make_contributor("alice"));
  TEST_CHECK(ordered_provenance->history[1].contributor == make_contributor("charlie"));
  TEST_CHECK(ordered_provenance->history[2].contributor == make_contributor("dana"));
  TEST_CHECK(ordered_provenance->history[3].contributor == make_contributor("erin"));
  TEST_CHECK(ordered_provenance->history[1].operation == CompositionHistoryOperation::overlay);
  TEST_CHECK(ordered_provenance->history[3].package == make_package_id("ordered_c"));
  return true;
}

bool test_invalid_composition_refusals()
{
  ContentPackage core = make_package("invalid_core", "1.0.0", "alice", "invalid.core");
  const ContentId trait_id = make_trait_id("invalid.core", "trait");
  const ContentId option_id = make_option_id("invalid.core", "option");
  const ContentId other_trait_id = make_trait_id("invalid.core", "other");
  core.definitions = {SyntheticDefinition{make_trait("invalid.core", "trait", "Trait", 1)},
                      SyntheticDefinition{make_trait("invalid.core", "other", "Other", 2)},
                      SyntheticDefinition{make_option("invalid.core", "option", "Option", 3,
                                                      make_trait_reference("invalid.core", "trait"))}};

  PackageCatalog base_catalog;
  TEST_OK(base_catalog.add(core));
  std::shared_ptr<const ResolvedContent> valid_content;
  TEST_OK(ct::content::resolve_content(base_catalog, profile_with("valid", {"invalid_core"}), valid_content));
  const std::shared_ptr<const ResolvedContent> preserved = valid_content;

  // Replacement or overlay family must match the target definition family.
  ContentPackage wrong_replacement = make_package("wrong_replace", "1.0.0", "bob", "invalid.replace");
  wrong_replacement.dependencies.push_back(
    PackageDependency{make_package_id("invalid_core"), make_constraint(">=1.0.0"), false});
  wrong_replacement.operations = {
    ContentOperation{trait_id, SyntheticOptionReplacement{"Wrong family", 1, std::nullopt}}};
  PackageCatalog wrong_replace_catalog;
  TEST_OK(wrong_replace_catalog.add(core));
  TEST_OK(wrong_replace_catalog.add(wrong_replacement));
  const auto wrong_replace_status = ct::content::resolve_content(
    wrong_replace_catalog, profile_with("wrong_replace_profile", {"wrong_replace"}), valid_content);
  TEST_ERROR_MESSAGE(wrong_replace_status, ErrorCategory::validation, "content.operation_family_mismatch",
                     "invalid.core:synthetic.trait/trait");
  TEST_CHECK(wrong_replace_status.diagnostics().front().message.find("wrong_replace") != std::string::npos);
  TEST_CHECK(valid_content == preserved);

  ContentPackage wrong_overlay = make_package("wrong_overlay", "1.0.0", "bob", "invalid.overlay");
  wrong_overlay.dependencies.push_back(
    PackageDependency{make_package_id("invalid_core"), make_constraint(">=1.0.0"), false});
  wrong_overlay.operations = {
    ContentOperation{trait_id, SyntheticOptionOverlay{"Wrong family", std::nullopt, std::nullopt, false}}};
  PackageCatalog wrong_overlay_catalog;
  TEST_OK(wrong_overlay_catalog.add(core));
  TEST_OK(wrong_overlay_catalog.add(wrong_overlay));
  TEST_ERROR(ct::content::resolve_content(wrong_overlay_catalog,
                                          profile_with("wrong_overlay_profile", {"wrong_overlay"}), valid_content),
             ErrorCategory::validation, "content.operation_family_mismatch");
  TEST_CHECK(valid_content == preserved);

  // A package cannot modify its own implicit addition.
  ContentPackage self_package = make_package("self_package", "1.0.0", "bob", "invalid.self");
  self_package.definitions = {SyntheticDefinition{make_trait("invalid.self", "own", "Own", 1)}};
  self_package.operations = {
    ContentOperation{make_trait_id("invalid.self", "own"), SyntheticTraitOverlay{"Changed", std::nullopt}}};
  PackageCatalog self_catalog;
  TEST_OK(self_catalog.add(self_package));
  const auto self_status =
    ct::content::resolve_content(self_catalog, profile_with("self_profile", {"self_package"}), valid_content);
  TEST_ERROR_MESSAGE(self_status, ErrorCategory::validation, "content.composition_conflict",
                     "invalid.self:synthetic.trait/own");
  TEST_CHECK(self_status.diagnostics().front().message.find("self_package") != std::string::npos);
  TEST_CHECK(valid_content == preserved);

  // Operation target must exist and be visible through declared dependencies.
  ContentPackage missing_target = make_package("missing_target", "1.0.0", "bob", "invalid.missing_op");
  missing_target.operations = {
    ContentOperation{make_trait_id("invalid.absent", "ghost"), SyntheticTraitOverlay{"Ghost", std::nullopt}}};
  PackageCatalog missing_catalog;
  TEST_OK(missing_catalog.add(missing_target));
  TEST_ERROR_MESSAGE(
    ct::content::resolve_content(missing_catalog, profile_with("missing_profile", {"missing_target"}), valid_content),
    ErrorCategory::validation, "content.operation_target_missing", "invalid.absent:synthetic.trait/ghost");

  ContentPackage hidden_modifier = make_package("hidden_modifier", "1.0.0", "bob", "invalid.hidden");
  hidden_modifier.operations = {ContentOperation{trait_id, SyntheticTraitOverlay{"Hidden", std::nullopt}}};
  PackageCatalog hidden_catalog;
  TEST_OK(hidden_catalog.add(core));
  TEST_OK(hidden_catalog.add(hidden_modifier));
  const auto hidden_status = ct::content::resolve_content(
    hidden_catalog, profile_with("hidden_profile", {"invalid_core", "hidden_modifier"}), valid_content);
  TEST_ERROR_MESSAGE(hidden_status, ErrorCategory::validation, "content.operation_not_visible",
                     "invalid.core:synthetic.trait/trait");
  TEST_CHECK(hidden_status.diagnostics().front().message.find("invalid_core") != std::string::npos);
  TEST_CHECK(valid_content == preserved);

  // A dependency-ordered operation cannot target an identity already disabled or removed.
  ContentPackage disabler = make_package("disabler_pack", "1.0.0", "bob", "invalid.disabler");
  disabler.dependencies.push_back(
    PackageDependency{make_package_id("invalid_core"), make_constraint(">=1.0.0"), false});
  disabler.operations = {ContentOperation{other_trait_id, DisableOperation{}}};
  ContentPackage follower = make_package("follower_pack", "1.0.0", "carol", "invalid.follower");
  follower.dependencies.push_back(
    PackageDependency{make_package_id("disabler_pack"), make_constraint(">=1.0.0"), false});
  follower.operations = {ContentOperation{other_trait_id, SyntheticTraitOverlay{"Late", std::nullopt}}};
  PackageCatalog disabled_chain;
  TEST_OK(disabled_chain.add(core));
  TEST_OK(disabled_chain.add(disabler));
  TEST_OK(disabled_chain.add(follower));
  const auto disabled_status = ct::content::resolve_content(
    disabled_chain, profile_with("disabled_chain_profile", {"follower_pack"}), valid_content);
  TEST_ERROR_MESSAGE(disabled_status, ErrorCategory::validation, "content.operation_target_unavailable",
                     "invalid.core:synthetic.trait/other");
  TEST_CHECK(disabled_status.diagnostics().front().message.find("disabled") != std::string::npos);
  TEST_CHECK(disabled_status.diagnostics().front().message.find("follower_pack") != std::string::npos);
  TEST_CHECK(valid_content == preserved);

  ContentPackage remover = disabler;
  remover.id = make_package_id("remover_pack");
  remover.operations = {ContentOperation{other_trait_id, RemoveOperation{}}};
  ContentPackage remove_follower = make_package("remove_follower", "1.0.0", "carol", "invalid.remove_follower");
  remove_follower.dependencies.push_back(
    PackageDependency{make_package_id("remover_pack"), make_constraint(">=1.0.0"), false});
  remove_follower.operations = {ContentOperation{other_trait_id, SyntheticTraitOverlay{"Late", std::nullopt}}};
  PackageCatalog removed_chain;
  TEST_OK(removed_chain.add(core));
  TEST_OK(removed_chain.add(remover));
  TEST_OK(removed_chain.add(remove_follower));
  const auto removed_status = ct::content::resolve_content(
    removed_chain, profile_with("removed_chain_profile", {"remove_follower"}), valid_content);
  TEST_ERROR_MESSAGE(removed_status, ErrorCategory::validation, "content.operation_target_unavailable",
                     "invalid.core:synthetic.trait/other");
  TEST_CHECK(removed_status.diagnostics().front().message.find("removed") != std::string::npos);
  TEST_CHECK(valid_content == preserved);

  // A reference introduced by an operation uses the modifying package's visibility.
  ContentPackage replacement_reference =
    make_package("replacement_reference", "1.0.0", "bob", "invalid.replacement_ref");
  replacement_reference.dependencies.push_back(
    PackageDependency{make_package_id("invalid_core"), make_constraint(">=1.0.0"), false});
  replacement_reference.operations = {ContentOperation{
    option_id, SyntheticOptionReplacement{"Option Replaced", 4, make_trait_reference("invalid.core", "other")}}};
  PackageCatalog reference_catalog;
  TEST_OK(reference_catalog.add(core));
  TEST_OK(reference_catalog.add(replacement_reference));
  std::shared_ptr<const ResolvedContent> replacement_result;
  TEST_OK(ct::content::resolve_content(
    reference_catalog, profile_with("replacement_reference_profile", {"replacement_reference"}), replacement_result));
  TEST_CHECK(replacement_result != nullptr);
  const SyntheticOptionDefinition* replaced_option = replacement_result->find_option(option_id);
  TEST_CHECK(replaced_option != nullptr);
  TEST_CHECK(replaced_option->trait.has_value());
  TEST_CHECK(replaced_option->trait->target == other_trait_id);
  const auto* replacement_provenance = replacement_result->provenance(option_id);
  TEST_CHECK(replacement_provenance != nullptr);
  TEST_CHECK(replacement_provenance->history.back().operation == CompositionHistoryOperation::replace);
  TEST_CHECK(replacement_provenance->history.back().package == make_package_id("replacement_reference"));
  return true;
}

bool test_provenance_separation_and_shared_contributors()
{
  auto build = [](std::string_view package_name, std::string_view contributor_name, std::string_view profile_name,
                  std::optional<SourceOrigin> origin)
  {
    ContentPackage package = make_package(package_name, "1.0.0", contributor_name, "shared.ns");
    package.definitions = {SyntheticDefinition{make_trait("shared.ns", "common", "Common", 7)}};
    package.source_origin = std::move(origin);
    PackageCatalog catalog;
    test_m3_support::require_ok(catalog.add(package), "add provenance package");
    return std::pair<PackageCatalog, ContentProfile>{std::move(catalog),
                                                     profile_with(std::string(profile_name), {package_name})};
  };

  auto authored_inputs = build("alpha_package", "alice", "profile_a", std::nullopt);
  auto converted_inputs = build("beta_package", "bob", "profile_b", SourceOrigin{"converted", "records/common.json"});
  std::shared_ptr<const ResolvedContent> authored;
  std::shared_ptr<const ResolvedContent> converted;
  TEST_OK(ct::content::resolve_content(authored_inputs.first, authored_inputs.second, authored));
  TEST_OK(ct::content::resolve_content(converted_inputs.first, converted_inputs.second, converted));
  TEST_CHECK(authored != nullptr);
  TEST_CHECK(converted != nullptr);

  // Semantic identity and fingerprints exclude provenance, packages and profile.
  TEST_CHECK(authored->revision() == converted->revision());
  TEST_CHECK(authored->semantic_fingerprint() == converted->semantic_fingerprint());
  TEST_CHECK(authored->semantic_text() == converted->semantic_text());
  TEST_CHECK(authored->provenance_fingerprint() != converted->provenance_fingerprint());
  TEST_CHECK(authored->provenance_text() != converted->provenance_text());
  TEST_CHECK(authored->semantic_text().find("alice") == std::string::npos);
  TEST_CHECK(authored->semantic_text().find("bob") == std::string::npos);
  TEST_CHECK(authored->semantic_text().find("profile_a") == std::string::npos);
  TEST_CHECK(authored->semantic_text().find("records/common.json") == std::string::npos);
  TEST_CHECK(authored->provenance_text().find("profile=profile_a") != std::string::npos);
  TEST_CHECK(authored->provenance_text().find("contributor=alice") != std::string::npos);
  TEST_CHECK(authored->provenance_text().find("origin=none") != std::string::npos);
  TEST_CHECK(converted->provenance_text().find("profile=profile_b") != std::string::npos);
  TEST_CHECK(converted->provenance_text().find("contributor=bob") != std::string::npos);
  TEST_CHECK(converted->provenance_text().find("origin=converted:records/common.json") != std::string::npos);

  TEST_CHECK(!authored->packages()[0].source_origin.has_value());
  TEST_CHECK(converted->packages()[0].source_origin.has_value());
  TEST_CHECK(converted->packages()[0].source_origin->kind == "converted");
  TEST_CHECK(converted->packages()[0].source_origin->locator == "records/common.json");

  const ContentId common_id = make_trait_id("shared.ns", "common");
  TEST_CHECK(authored->provenance(common_id) != nullptr);
  TEST_CHECK(converted->provenance(common_id) != nullptr);
  TEST_CHECK(authored->provenance(common_id)->history[0].contributor == make_contributor("alice"));
  TEST_CHECK(converted->provenance(common_id)->history[0].contributor == make_contributor("bob"));
  TEST_CHECK(authored->provenance(common_id)->history[0].package == make_package_id("alpha_package"));
  TEST_CHECK(converted->provenance(common_id)->history[0].package == make_package_id("beta_package"));

  // The same contributor may author multiple packages; every attribution entry is retained.
  ContentPackage base = make_package("shared_base", "1.0.0", "shared_author", "shared.base");
  base.definitions = {SyntheticDefinition{make_trait("shared.base", "target", "Target", 1)}};
  ContentPackage addon = make_package("shared_addon", "1.0.0", "shared_author", "shared.addon");
  addon.dependencies.push_back(PackageDependency{make_package_id("shared_base"), make_constraint(">=1.0.0"), false});
  addon.operations = {ContentOperation{make_trait_id("shared.base", "target"), SyntheticTraitOverlay{"Updated", 8}}};
  PackageCatalog shared_catalog;
  TEST_OK(shared_catalog.add(base));
  TEST_OK(shared_catalog.add(addon));
  std::shared_ptr<const ResolvedContent> shared;
  TEST_OK(ct::content::resolve_content(shared_catalog, profile_with("shared_profile", {"shared_addon"}), shared));
  TEST_CHECK(shared != nullptr);
  TEST_CHECK(shared->packages().size() == 2u);
  TEST_CHECK(shared->packages()[0].contributor == make_contributor("shared_author"));
  TEST_CHECK(shared->packages()[1].contributor == make_contributor("shared_author"));
  const auto* shared_history = shared->provenance(make_trait_id("shared.base", "target"));
  TEST_CHECK(shared_history != nullptr);
  TEST_CHECK(shared_history->history.size() == 2u);
  TEST_CHECK(shared_history->history[0].contributor == make_contributor("shared_author"));
  TEST_CHECK(shared_history->history[0].package == make_package_id("shared_base"));
  TEST_CHECK(shared_history->history[1].contributor == make_contributor("shared_author"));
  TEST_CHECK(shared_history->history[1].package == make_package_id("shared_addon"));
  TEST_CHECK(shared_history->history[1].operation == CompositionHistoryOperation::overlay);
  TEST_CHECK(shared->provenance_text().find("history id=shared.base:synthetic.trait/target index=0") !=
             std::string::npos);
  TEST_CHECK(shared->provenance_text().find("history id=shared.base:synthetic.trait/target index=1") !=
             std::string::npos);
  return true;
}

} // namespace

int main()
{
  if (!test_explicit_add_replace_overlay_disable_remove())
    return 1;
  if (!test_ordered_modifiers_and_conflict_detection())
    return 2;
  if (!test_invalid_composition_refusals())
    return 3;
  if (!test_provenance_separation_and_shared_contributors())
    return 4;
  return 0;
}
