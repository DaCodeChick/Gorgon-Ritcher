#include "test_m3_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/composition.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

using ct::content::CompositionHistoryOperation;
using ct::content::ContentId;
using ct::content::ContentLimits;
using ct::content::ContentOperation;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::ContentReference;
using ct::content::DefinitionStatus;
using ct::content::DisableOperation;
using ct::content::PackageCatalog;
using ct::content::PackageDependency;
using ct::content::PackageId;
using ct::content::RemoveOperation;
using ct::content::ResolutionOptions;
using ct::content::ResolvedContent;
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
using test_m3_support::make_family;
using test_m3_support::make_option;
using test_m3_support::make_option_id;
using test_m3_support::make_package;
using test_m3_support::make_package_id;
using test_m3_support::make_trait;
using test_m3_support::make_trait_id;
using test_m3_support::make_trait_reference;
using test_m3_support::make_version;

ContentProfile make_profile(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(make_package_id(root));
  return profile;
}

bool test_valid_resolution_and_canonical_trace()
{
  ContentPackage base = make_package("base_campaign", "1.2.0", "alice", "starlight.core");
  base.definitions.push_back(SyntheticDefinition{
    make_option("starlight.core", "starter", "Starter", 7, make_trait_reference("starlight.core", "spark"))});
  base.definitions.push_back(SyntheticDefinition{make_trait("starlight.core", "spark", "Spark", 5)});

  ContentPackage expansion = make_package("expansion_pack", "2.0.0", "bob", "starlight.expansion");
  expansion.dependencies.push_back(
    PackageDependency{make_package_id("base_campaign"), make_constraint(">=1.0.0"), false});
  expansion.definitions.push_back(SyntheticDefinition{
    make_option("starlight.expansion", "combo", "Combo", 9, make_trait_reference("starlight.core", "spark"))});
  expansion.definitions.push_back(SyntheticDefinition{make_trait("starlight.expansion", "echo", "Echo", 3)});

  PackageCatalog catalog;
  TEST_OK(catalog.add(base));
  TEST_OK(catalog.add(expansion));
  TEST_CHECK(catalog.size() == 2u);
  TEST_CHECK(catalog.find(base.id) != nullptr);
  TEST_CHECK(catalog.find(expansion.id) != nullptr);
  TEST_CHECK(catalog.find(make_package_id("absent_pack")) == nullptr);

  const ContentProfile profile = make_profile("starlight_demo", {"expansion_pack"});
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(ct::content::resolve_content(catalog, profile, content));
  TEST_CHECK(content != nullptr);
  TEST_CHECK(content->profile_name() == "starlight_demo");
  TEST_CHECK(content->definition_count() == 4u);
  TEST_CHECK(content->definitions().size() == 4u);
  TEST_CHECK(content->packages().size() == 2u);
  TEST_CHECK(content->packages()[0].id == make_package_id("base_campaign"));
  TEST_CHECK(content->packages()[0].version == make_version("1.2.0"));
  TEST_CHECK(content->packages()[0].contributor == make_contributor("alice"));
  TEST_CHECK(content->packages()[1].id == make_package_id("expansion_pack"));
  TEST_CHECK(content->packages()[1].version == make_version("2.0.0"));
  TEST_CHECK(content->packages()[1].contributor == make_contributor("bob"));
  TEST_CHECK(content->packages()[1].dependencies.size() == 1u);
  TEST_CHECK(content->packages()[1].dependencies[0].id == make_package_id("base_campaign"));
  TEST_CHECK(content->packages()[1].dependencies[0].selected);
  TEST_CHECK(!content->packages()[1].dependencies[0].optional);

  const ContentId starter_id = make_option_id("starlight.core", "starter");
  const ContentId spark_id = make_trait_id("starlight.core", "spark");
  const ContentId combo_id = make_option_id("starlight.expansion", "combo");
  const ContentId echo_id = make_trait_id("starlight.expansion", "echo");
  const std::vector<ContentId> expected_order{starter_id, spark_id, combo_id, echo_id};
  TEST_CHECK(content->definitions().size() == expected_order.size());
  for (std::size_t index = 0; index < expected_order.size(); ++index)
    TEST_CHECK(ct::content::definition_id(content->definitions()[index].definition) == expected_order[index]);

  const SyntheticTraitDefinition* spark = content->find_trait(spark_id);
  TEST_CHECK(spark != nullptr);
  TEST_CHECK(spark->label == "Spark");
  TEST_CHECK(spark->magnitude == 5);
  const SyntheticOptionDefinition* starter = content->find_option(starter_id);
  TEST_CHECK(starter != nullptr);
  TEST_CHECK(starter->label == "Starter");
  TEST_CHECK(starter->value == 7);
  TEST_CHECK(starter->trait.has_value());
  TEST_CHECK(starter->trait->expected_family.value() == "synthetic.trait");
  TEST_CHECK(starter->trait->target == spark_id);
  TEST_CHECK(content->find_trait(starter->trait->target) == spark);
  TEST_CHECK(content->find_option(spark_id) == nullptr);
  TEST_CHECK(content->find_trait(starter_id) == nullptr);
  TEST_CHECK(content->find(make_option_id("starlight.expansion", "combo")) != nullptr);
  TEST_CHECK(content->find(make_trait_id("starlight.core", "absent")) == nullptr);
  TEST_CHECK(content->find(ContentId{}) == nullptr);

  const auto* spark_provenance = content->provenance(spark_id);
  TEST_CHECK(spark_provenance != nullptr);
  TEST_CHECK(spark_provenance->status == DefinitionStatus::resolved);
  TEST_CHECK(spark_provenance->history.size() == 1u);
  TEST_CHECK(spark_provenance->history[0].contributor == make_contributor("alice"));
  TEST_CHECK(spark_provenance->history[0].package == make_package_id("base_campaign"));
  TEST_CHECK(spark_provenance->history[0].version == make_version("1.2.0"));
  TEST_CHECK(spark_provenance->history[0].operation == CompositionHistoryOperation::add);
  const auto* combo_provenance = content->provenance(combo_id);
  TEST_CHECK(combo_provenance != nullptr);
  TEST_CHECK(combo_provenance->history[0].contributor == make_contributor("bob"));
  TEST_CHECK(combo_provenance->history[0].package == make_package_id("expansion_pack"));
  TEST_CHECK(content->provenance(make_trait_id("starlight.core", "absent")) == nullptr);

  TEST_CHECK(content->revision().starts_with("ct-content-v1-"));
  TEST_CHECK(content->revision().size() == 30u);
  TEST_CHECK(content->semantic_fingerprint() != 0u);
  TEST_CHECK(content->provenance_fingerprint() != 0u);
  TEST_CHECK(content->semantic_fingerprint() != content->provenance_fingerprint());
  TEST_CHECK(content->semantic_text().starts_with("ct-content-semantic-v1\n"));
  TEST_CHECK(content->provenance_text().starts_with("ct-content-trace-v1\n"));

  // Semantic text excludes provenance, profile and package selection data.
  TEST_CHECK(content->semantic_text().find("alice") == std::string::npos);
  TEST_CHECK(content->semantic_text().find("bob") == std::string::npos);
  TEST_CHECK(content->semantic_text().find("base_campaign") == std::string::npos);
  TEST_CHECK(content->semantic_text().find("expansion_pack") == std::string::npos);
  TEST_CHECK(content->semantic_text().find("starlight_demo") == std::string::npos);
  TEST_CHECK(content->semantic_text().find("history") == std::string::npos);
  TEST_CHECK(content->provenance_text().find("profile=starlight_demo") != std::string::npos);
  TEST_CHECK(content->provenance_text().find("package id=base_campaign") != std::string::npos);
  TEST_CHECK(content->provenance_text().find("contributor=alice") != std::string::npos);
  TEST_CHECK(content->provenance_text().find("dependency package=expansion_pack target=base_campaign") !=
             std::string::npos);
  TEST_CHECK(content->provenance_text().find("optional=0 selected=1") != std::string::npos);
  TEST_CHECK(content->provenance_text().find("operation=add") != std::string::npos);

  // Repeated resolution from equivalent inputs produces the same graph and traces.
  std::shared_ptr<const ResolvedContent> repeated;
  TEST_OK(ct::content::resolve_content(catalog, profile, repeated));
  TEST_CHECK(repeated != nullptr);
  TEST_CHECK(repeated->revision() == content->revision());
  TEST_CHECK(repeated->semantic_fingerprint() == content->semantic_fingerprint());
  TEST_CHECK(repeated->provenance_fingerprint() == content->provenance_fingerprint());
  TEST_CHECK(repeated->semantic_text() == content->semantic_text());
  TEST_CHECK(repeated->provenance_text() == content->provenance_text());
  TEST_CHECK(repeated->packages() == content->packages());
  TEST_CHECK(repeated->definitions() == content->definitions());
  TEST_CHECK(repeated->provenance_records() == content->provenance_records());
  return true;
}

bool test_reference_diagnostics()
{
  // Missing target identity.
  {
    ContentPackage package = make_package("alpha_pack", "1.0.0", "alice", "alpha.one");
    package.definitions.push_back(SyntheticDefinition{
      make_option("alpha.one", "broken", "Broken", 1, make_trait_reference("alpha.two", "missing"))});
    PackageCatalog catalog;
    TEST_OK(catalog.add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = ct::content::resolve_content(catalog, make_profile("alpha_profile", {"alpha_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::validation, "content.reference_unresolved",
                       "alpha.one:synthetic.option/broken");
    TEST_CHECK(status.diagnostics().front().message.find("alpha.two:synthetic.trait/missing") != std::string::npos);
    TEST_CHECK(status.diagnostics().front().message.find("alpha_pack") != std::string::npos);
    TEST_CHECK(status.diagnostics().front().message.find("alice") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Declared expected family does not match the target identity family.
  {
    ContentPackage package = make_package("family_pack", "1.0.0", "alice", "family.ns");
    package.definitions.push_back(SyntheticDefinition{make_option("family.ns", "other", "Other", 1)});
    package.definitions.push_back(SyntheticDefinition{
      make_option("family.ns", "subject", "Subject", 2,
                  ContentReference{make_family("synthetic.trait"), make_option_id("family.ns", "other")})});
    PackageCatalog catalog;
    TEST_OK(catalog.add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = ct::content::resolve_content(catalog, make_profile("family_profile", {"family_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::validation, "content.reference_family_mismatch",
                       "family.ns:synthetic.option/subject");
    TEST_CHECK(status.diagnostics().front().message.find("synthetic.trait") != std::string::npos);
    TEST_CHECK(status.diagnostics().front().message.find("synthetic.option") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Synthetic option trait references must declare the synthetic.trait family.
  {
    ContentPackage package = make_package("schema_pack", "1.0.0", "alice", "schema.ns");
    package.definitions.push_back(SyntheticDefinition{make_option("schema.ns", "other", "Other", 1)});
    package.definitions.push_back(SyntheticDefinition{
      make_option("schema.ns", "subject", "Subject", 2,
                  ContentReference{make_family("synthetic.option"), make_option_id("schema.ns", "other")})});
    PackageCatalog catalog;
    TEST_OK(catalog.add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = ct::content::resolve_content(catalog, make_profile("schema_profile", {"schema_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::validation, "content.reference_family_mismatch",
                       "require family 'synthetic.trait'");
    TEST_CHECK(out == nullptr);
  }

  // Target exists but belongs to a package that is not a declared dependency.
  {
    ContentPackage alpha = make_package("alpha_pack", "1.0.0", "alice", "alpha.one");
    alpha.definitions.push_back(
      SyntheticDefinition{make_option("alpha.one", "viewer", "Viewer", 1, make_trait_reference("beta.one", "secret"))});
    ContentPackage beta = make_package("beta_pack", "1.0.0", "bob", "beta.one");
    beta.definitions.push_back(SyntheticDefinition{make_trait("beta.one", "secret", "Secret", 4)});
    PackageCatalog catalog;
    TEST_OK(catalog.add(alpha));
    TEST_OK(catalog.add(beta));

    std::shared_ptr<const ResolvedContent> out;
    const auto hidden_status =
      ct::content::resolve_content(catalog, make_profile("hidden_profile", {"alpha_pack", "beta_pack"}), out);
    TEST_ERROR_MESSAGE(hidden_status, ErrorCategory::validation, "content.reference_not_visible",
                       "alpha.one:synthetic.option/viewer");
    TEST_CHECK(hidden_status.diagnostics().front().message.find("beta_pack") != std::string::npos);
    TEST_CHECK(out == nullptr);

    const auto absent_status =
      ct::content::resolve_content(catalog, make_profile("alpha_profile", {"alpha_pack"}), out);
    TEST_ERROR(absent_status, ErrorCategory::validation, "content.reference_unresolved");
    TEST_CHECK(out == nullptr);
  }

  // Structurally invalid reference values are rejected during package validation.
  {
    ContentPackage package = make_package("shape_pack", "1.0.0", "alice", "shape.ns");
    package.definitions.push_back(SyntheticDefinition{make_option("shape.ns", "bad", "Bad", 1, ContentReference{})});
    PackageCatalog catalog;
    TEST_ERROR(catalog.add(package), ErrorCategory::validation, "content.invalid_reference");
    TEST_CHECK(catalog.size() == 0u);

    ContentPackage operation_package = make_package("operation_pack", "1.0.0", "alice", "operation.ns");
    operation_package.operations.push_back(ContentOperation{
      make_option_id("shape.ns", "target"), SyntheticOptionReplacement{"Label", 1, ContentReference{}}});
    TEST_ERROR(catalog.add(operation_package), ErrorCategory::validation, "content.invalid_reference");
    TEST_CHECK(catalog.size() == 0u);
  }

  // Disabled target referenced by an active definition.
  {
    ContentPackage base = make_package("core_pack", "1.0.0", "alice", "core.ns");
    base.definitions.push_back(SyntheticDefinition{make_trait("core.ns", "target", "Target", 1)});
    base.definitions.push_back(
      SyntheticDefinition{make_option("core.ns", "holder", "Holder", 1, make_trait_reference("core.ns", "target"))});
    ContentPackage override_package = make_package("override_pack", "1.0.0", "bob", "override.ns");
    override_package.dependencies.push_back(
      PackageDependency{make_package_id("core_pack"), make_constraint(">=1.0.0"), false});
    override_package.operations.push_back(ContentOperation{make_trait_id("core.ns", "target"), DisableOperation{}});
    PackageCatalog disabled_catalog;
    TEST_OK(disabled_catalog.add(base));
    TEST_OK(disabled_catalog.add(override_package));

    std::shared_ptr<const ResolvedContent> out;
    const auto disabled_status =
      ct::content::resolve_content(disabled_catalog, make_profile("disabled_profile", {"override_pack"}), out);
    TEST_ERROR_MESSAGE(disabled_status, ErrorCategory::validation, "content.reference_disabled",
                       "core.ns:synthetic.option/holder");
    TEST_CHECK(disabled_status.diagnostics().front().message.find("core.ns:synthetic.trait/target") !=
               std::string::npos);
    TEST_CHECK(out == nullptr);

    ContentPackage remove_package = override_package;
    remove_package.operations[0] = ContentOperation{make_trait_id("core.ns", "target"), RemoveOperation{}};
    PackageCatalog removed_catalog;
    TEST_OK(removed_catalog.add(base));
    TEST_OK(removed_catalog.add(remove_package));
    const auto removed_status =
      ct::content::resolve_content(removed_catalog, make_profile("removed_profile", {"override_pack"}), out);
    TEST_ERROR_MESSAGE(removed_status, ErrorCategory::validation, "content.reference_removed",
                       "core.ns:synthetic.option/holder");
    TEST_CHECK(out == nullptr);
  }
  return true;
}

bool test_dependencies_cycles_and_deterministic_order()
{
  // Missing required dependency fails with package, contributor and constraint context.
  {
    ContentPackage root = make_package("root_pkg", "1.0.0", "carol", "root.ns");
    root.dependencies.push_back(PackageDependency{make_package_id("missing_dep"), make_constraint(">=1.0.0"), false});
    root.definitions.push_back(SyntheticDefinition{make_trait("root.ns", "item", "Item", 1)});
    PackageCatalog catalog;
    TEST_OK(catalog.add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = ct::content::resolve_content(catalog, make_profile("root_profile", {"root_pkg"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::validation, "content.missing_dependency", "missing_dep");
    TEST_CHECK(status.diagnostics().front().message.find("root_pkg") != std::string::npos);
    TEST_CHECK(status.diagnostics().front().message.find("carol") != std::string::npos);
    TEST_CHECK(status.diagnostics().front().message.find(">=1.0.0") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Absent optional dependency is skipped and recorded as unselected.
  {
    ContentPackage root = make_package("optional_root", "1.0.0", "carol", "optional.ns");
    root.dependencies.push_back(
      PackageDependency{make_package_id("optional_absent"), make_constraint(">=1.0.0"), true});
    root.definitions.push_back(SyntheticDefinition{make_trait("optional.ns", "item", "Item", 1)});
    PackageCatalog catalog;
    TEST_OK(catalog.add(root));
    std::shared_ptr<const ResolvedContent> out;
    TEST_OK(ct::content::resolve_content(catalog, make_profile("optional_profile", {"optional_root"}), out));
    TEST_CHECK(out != nullptr);
    TEST_CHECK(out->packages().size() == 1u);
    TEST_CHECK(out->packages()[0].dependencies.size() == 1u);
    TEST_CHECK(out->packages()[0].dependencies[0].optional);
    TEST_CHECK(!out->packages()[0].dependencies[0].selected);
    TEST_CHECK(out->provenance_text().find("optional=1 selected=0") != std::string::npos);
  }

  // Required version mismatch and present-but-incompatible optional dependency fail explicitly.
  {
    ContentPackage dependency = make_package("dep_pkg", "1.5.0", "dave", "dep.ns");
    dependency.definitions.push_back(SyntheticDefinition{make_trait("dep.ns", "thing", "Thing", 1)});
    ContentPackage root = make_package("version_root", "1.0.0", "carol", "version.ns");
    root.dependencies.push_back(PackageDependency{make_package_id("dep_pkg"), make_constraint(">=2.0.0"), false});
    PackageCatalog catalog;
    TEST_OK(catalog.add(dependency));
    TEST_OK(catalog.add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto mismatch = ct::content::resolve_content(catalog, make_profile("version_profile", {"version_root"}), out);
    TEST_ERROR_MESSAGE(mismatch, ErrorCategory::validation, "content.dependency_version_mismatch", "dep_pkg");
    TEST_CHECK(mismatch.diagnostics().front().message.find("1.5.0") != std::string::npos);
    TEST_CHECK(mismatch.diagnostics().front().message.find(">=2.0.0") != std::string::npos);
    TEST_CHECK(out == nullptr);

    ContentPackage optional_root = root;
    optional_root.id = make_package_id("optional_version_root");
    optional_root.owned_namespaces = {test_m3_support::make_namespace("optional_version.ns")};
    optional_root.definitions = {SyntheticDefinition{make_trait("optional_version.ns", "item", "Item", 1)}};
    optional_root.dependencies[0].optional = true;
    TEST_OK(catalog.add(optional_root));
    const auto optional_mismatch =
      ct::content::resolve_content(catalog, make_profile("optional_version_profile", {"optional_version_root"}), out);
    TEST_ERROR(optional_mismatch, ErrorCategory::validation, "content.dependency_version_mismatch");
    TEST_CHECK(out == nullptr);
  }

  // Present optional dependency satisfying its constraint is selected transitively.
  {
    ContentPackage dependency = make_package("optional_dep", "1.5.0", "dave", "optional_dep.ns");
    dependency.definitions.push_back(SyntheticDefinition{make_trait("optional_dep.ns", "thing", "Thing", 1)});
    ContentPackage root = make_package("optional_present", "1.0.0", "carol", "optional_present.ns");
    root.dependencies.push_back(PackageDependency{make_package_id("optional_dep"), make_constraint(">=1.0.0"), true});
    root.definitions.push_back(SyntheticDefinition{
      make_option("optional_present.ns", "uses", "Uses", 1, make_trait_reference("optional_dep.ns", "thing"))});
    PackageCatalog catalog;
    TEST_OK(catalog.add(dependency));
    TEST_OK(catalog.add(root));
    std::shared_ptr<const ResolvedContent> out;
    TEST_OK(ct::content::resolve_content(catalog, make_profile("optional_present_profile", {"optional_present"}), out));
    TEST_CHECK(out->packages().size() == 2u);
    TEST_CHECK(out->packages()[0].id == make_package_id("optional_dep"));
    TEST_CHECK(out->packages()[1].dependencies[0].selected);
    TEST_CHECK(out->find(make_option_id("optional_present.ns", "uses")) != nullptr);
    TEST_CHECK(out->provenance_text().find("optional=1 selected=1") != std::string::npos);
  }

  // Explicit dependency cycle produces a deterministic cycle path.
  {
    ContentPackage a = make_package("cycle_a", "1.0.0", "alice", "cycle.a");
    a.dependencies.push_back(PackageDependency{make_package_id("cycle_b"), make_constraint(">=1.0.0"), false});
    ContentPackage b = make_package("cycle_b", "1.0.0", "bob", "cycle.b");
    b.dependencies.push_back(PackageDependency{make_package_id("cycle_c"), make_constraint(">=1.0.0"), false});
    ContentPackage c = make_package("cycle_c", "1.0.0", "carol", "cycle.c");
    c.dependencies.push_back(PackageDependency{make_package_id("cycle_a"), make_constraint(">=1.0.0"), false});
    PackageCatalog catalog;
    TEST_OK(catalog.add(a));
    TEST_OK(catalog.add(b));
    TEST_OK(catalog.add(c));
    std::shared_ptr<const ResolvedContent> out;
    const auto first = ct::content::resolve_content(catalog, make_profile("cycle_profile", {"cycle_a"}), out);
    TEST_ERROR_MESSAGE(first, ErrorCategory::validation, "content.dependency_cycle",
                       "cycle_a -> cycle_b -> cycle_c -> cycle_a");
    TEST_CHECK(out == nullptr);
    const auto second =
      ct::content::resolve_content(catalog, make_profile("cycle_profile", {"cycle_c", "cycle_a"}), out);
    TEST_ERROR_MESSAGE(second, ErrorCategory::validation, "content.dependency_cycle",
                       "cycle_a -> cycle_b -> cycle_c -> cycle_a");
    TEST_CHECK(first.diagnostics().front().message == second.diagnostics().front().message);
  }

  // Equivalent inputs under different enumeration orders resolve to identical content.
  {
    auto build = [](bool reversed)
    {
      ContentPackage leaf = make_package("leaf_pkg", "1.0.0", "leaf_author", "leaf.ns");
      leaf.owned_namespaces = {test_m3_support::make_namespace(reversed ? "leaf.aux" : "leaf.ns"),
                               test_m3_support::make_namespace(reversed ? "leaf.ns" : "leaf.aux")};
      leaf.definitions = {SyntheticDefinition{make_trait("leaf.ns", "root", "Root", 1)}};

      ContentPackage base = make_package("base_campaign", "1.2.0", "alice", "base.ns");
      base.owned_namespaces = {test_m3_support::make_namespace(reversed ? "base.aux" : "base.ns"),
                               test_m3_support::make_namespace(reversed ? "base.ns" : "base.aux")};
      base.dependencies.push_back(PackageDependency{make_package_id("leaf_pkg"), make_constraint(">=1.0.0"), false});
      const SyntheticDefinition starter{
        make_option("base.ns", "starter", "Starter", 7, make_trait_reference("base.ns", "spark"))};
      const SyntheticDefinition spark{make_trait("base.ns", "spark", "Spark", 5)};
      if (reversed)
        base.definitions = {starter, spark};
      else
        base.definitions = {spark, starter};

      ContentPackage expansion = make_package("expansion_pack", "2.0.0", "bob", "exp.ns");
      expansion.owned_namespaces = {test_m3_support::make_namespace(reversed ? "exp.aux" : "exp.ns"),
                                    test_m3_support::make_namespace(reversed ? "exp.ns" : "exp.aux")};
      const PackageDependency base_dependency{make_package_id("base_campaign"), make_constraint(">=1.0.0"), false};
      const PackageDependency leaf_dependency{make_package_id("leaf_pkg"), make_constraint(">=1.0.0"), false};
      if (reversed)
        expansion.dependencies = {leaf_dependency, base_dependency};
      else
        expansion.dependencies = {base_dependency, leaf_dependency};
      expansion.definitions = {
        SyntheticDefinition{make_option("exp.ns", "combo", "Combo", 9, make_trait_reference("base.ns", "spark"))},
        SyntheticDefinition{make_trait("exp.ns", "echo", "Echo", 3)}};
      if (reversed)
        std::swap(expansion.definitions[0], expansion.definitions[1]);

      ContentPackage side = make_package("side_pack", "1.0.0", "side_author", "side.ns");
      side.dependencies.push_back(PackageDependency{make_package_id("leaf_pkg"), make_constraint(">=1.0.0"), false});
      side.definitions = {SyntheticDefinition{make_trait("side.ns", "marker", "Marker", 1)}};

      PackageCatalog catalog;
      if (reversed)
      {
        test_m3_support::require_ok(catalog.add(expansion), "add expansion");
        test_m3_support::require_ok(catalog.add(base), "add base");
        test_m3_support::require_ok(catalog.add(leaf), "add leaf");
        test_m3_support::require_ok(catalog.add(side), "add side");
      }
      else
      {
        test_m3_support::require_ok(catalog.add(leaf), "add leaf");
        test_m3_support::require_ok(catalog.add(base), "add base");
        test_m3_support::require_ok(catalog.add(expansion), "add expansion");
        test_m3_support::require_ok(catalog.add(side), "add side");
      }
      ContentProfile profile = make_profile("permuted_profile", {"expansion_pack", "side_pack"});
      if (reversed)
        std::swap(profile.packages[0], profile.packages[1]);
      return std::pair<PackageCatalog, ContentProfile>{std::move(catalog), std::move(profile)};
    };

    auto first_inputs = build(false);
    auto second_inputs = build(true);
    std::shared_ptr<const ResolvedContent> first;
    std::shared_ptr<const ResolvedContent> second;
    TEST_OK(ct::content::resolve_content(first_inputs.first, first_inputs.second, first));
    TEST_OK(ct::content::resolve_content(second_inputs.first, second_inputs.second, second));
    TEST_CHECK(first != nullptr);
    TEST_CHECK(second != nullptr);
    TEST_CHECK(first->revision() == second->revision());
    TEST_CHECK(first->semantic_fingerprint() == second->semantic_fingerprint());
    TEST_CHECK(first->provenance_fingerprint() == second->provenance_fingerprint());
    TEST_CHECK(first->semantic_text() == second->semantic_text());
    TEST_CHECK(first->provenance_text() == second->provenance_text());
    TEST_CHECK(first->packages() == second->packages());
    TEST_CHECK(first->definitions() == second->definitions());
    TEST_CHECK(first->provenance_records() == second->provenance_records());
    TEST_CHECK(first->packages().size() == 4u);
    TEST_CHECK(first->packages()[0].id == make_package_id("leaf_pkg"));
    TEST_CHECK(first->packages()[1].id == make_package_id("base_campaign"));
    TEST_CHECK(first->packages()[2].id == make_package_id("expansion_pack"));
    TEST_CHECK(first->packages()[3].id == make_package_id("side_pack"));
    TEST_CHECK(first->packages()[1].owned_namespaces.size() == 2u);
    TEST_CHECK(first->packages()[1].owned_namespaces[0].value() == "base.aux");
    TEST_CHECK(first->packages()[1].owned_namespaces[1].value() == "base.ns");
    TEST_CHECK(first->packages()[2].dependencies.size() == 2u);
    TEST_CHECK(first->packages()[2].dependencies[0].id == make_package_id("base_campaign"));
    TEST_CHECK(first->packages()[2].dependencies[1].id == make_package_id("leaf_pkg"));
  }

  // Deterministic missing-dependency diagnostics do not depend on catalog insertion order.
  {
    ContentPackage root = make_package("diag_root", "1.0.0", "diagnostic_author", "diag.ns");
    root.dependencies.push_back(PackageDependency{make_package_id("diag_missing"), make_constraint(">=1.0.0"), false});
    ContentPackage unrelated = make_package("unrelated", "1.0.0", "other_author", "unrelated.ns");
    PackageCatalog first_catalog;
    TEST_OK(first_catalog.add(root));
    TEST_OK(first_catalog.add(unrelated));
    PackageCatalog second_catalog;
    TEST_OK(second_catalog.add(unrelated));
    TEST_OK(second_catalog.add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto first = ct::content::resolve_content(first_catalog, make_profile("diag_profile", {"diag_root"}), out);
    const auto second = ct::content::resolve_content(second_catalog, make_profile("diag_profile", {"diag_root"}), out);
    TEST_ERROR(first, ErrorCategory::validation, "content.missing_dependency");
    TEST_ERROR(second, ErrorCategory::validation, "content.missing_dependency");
    TEST_CHECK(first.diagnostics().front().message == second.diagnostics().front().message);
  }
  return true;
}

bool test_package_duplicate_name_and_profile_errors()
{
  ContentPackage package = make_package("dup_pack", "1.0.0", "alice", "dup.ns");
  package.definitions = {SyntheticDefinition{make_trait("dup.ns", "item", "Item", 1)}};
  PackageCatalog catalog;
  TEST_OK(catalog.add(package));
  ContentPackage duplicate = package;
  duplicate.version = make_version("9.0.0");
  TEST_ERROR_MESSAGE(catalog.add(duplicate), ErrorCategory::validation, "content.duplicate_package", "dup_pack");
  TEST_CHECK(catalog.size() == 1u);
  TEST_CHECK(catalog.find(package.id)->version == make_version("1.0.0"));

  ContentPackage duplicate_definition = make_package("dup_def_pack", "1.0.0", "alice", "dup_def.ns");
  const SyntheticDefinition definition{make_trait("dup_def.ns", "item", "Item", 1)};
  duplicate_definition.definitions = {definition, definition};
  TEST_ERROR_MESSAGE(catalog.add(duplicate_definition), ErrorCategory::validation, "content.duplicate_definition",
                     "dup_def.ns:synthetic.trait/item");
  TEST_CHECK(catalog.size() == 1u);

  ContentPackage not_owned = make_package("owner_pack", "1.0.0", "alice", "owned.ns");
  not_owned.definitions = {SyntheticDefinition{make_trait("other.ns", "item", "Item", 1)}};
  TEST_ERROR_MESSAGE(catalog.add(not_owned), ErrorCategory::validation, "content.identity_not_owned", "other.ns");
  TEST_CHECK(catalog.size() == 1u);

  ContentPackage wrong_family = make_package("family_def_pack", "1.0.0", "alice", "family_def.ns");
  SyntheticTraitDefinition mismatched = make_trait("family_def.ns", "item", "Item", 1);
  mismatched.id = make_option_id("family_def.ns", "item");
  wrong_family.definitions = {SyntheticDefinition{mismatched}};
  TEST_ERROR_MESSAGE(catalog.add(wrong_family), ErrorCategory::validation, "content.definition_family_mismatch",
                     "family_def.ns:synthetic.option/item");
  TEST_CHECK(catalog.size() == 1u);

  ContentPackage first_conflict = make_package("conflict_one", "1.0.0", "alice", "shared.ns");
  first_conflict.definitions = {SyntheticDefinition{make_trait("shared.ns", "one", "One", 1)}};
  ContentPackage second_conflict = make_package("conflict_two", "1.0.0", "bob", "shared.ns");
  second_conflict.definitions = {SyntheticDefinition{make_trait("shared.ns", "two", "Two", 2)}};
  PackageCatalog conflict_catalog;
  TEST_OK(conflict_catalog.add(first_conflict));
  TEST_OK(conflict_catalog.add(second_conflict));
  std::shared_ptr<const ResolvedContent> out;
  const auto conflict_status = ct::content::resolve_content(
    conflict_catalog, make_profile("conflict_profile", {"conflict_one", "conflict_two"}), out);
  TEST_ERROR_MESSAGE(conflict_status, ErrorCategory::validation, "content.namespace_conflict", "shared.ns");
  TEST_CHECK(conflict_status.diagnostics().front().message.find("conflict_one") != std::string::npos);
  TEST_CHECK(conflict_status.diagnostics().front().message.find("conflict_two") != std::string::npos);
  TEST_CHECK(out == nullptr);
  TEST_OK(ct::content::resolve_content(conflict_catalog, make_profile("one_profile", {"conflict_one"}), out));
  TEST_CHECK(out != nullptr);
  TEST_CHECK(out->definition_count() == 1u);

  // Profile validation failures.
  out.reset();
  const auto bad_name = ct::content::resolve_content(catalog, ContentProfile{"BadProfile", {package.id}}, out);
  TEST_ERROR(bad_name, ErrorCategory::validation, "content.invalid_profile");
  TEST_CHECK(out == nullptr);

  const auto duplicate_root =
    ct::content::resolve_content(catalog, make_profile("dup_root", {"dup_pack", "dup_pack"}), out);
  TEST_ERROR_MESSAGE(duplicate_root, ErrorCategory::validation, "content.invalid_profile", "dup_pack");
  TEST_CHECK(out == nullptr);

  ContentProfile invalid_root;
  invalid_root.name = "invalid_root";
  invalid_root.packages.push_back(PackageId{});
  TEST_ERROR(ct::content::resolve_content(catalog, invalid_root, out), ErrorCategory::validation,
             "content.invalid_profile");
  TEST_CHECK(out == nullptr);

  const auto missing_root = ct::content::resolve_content(catalog, make_profile("missing_root", {"absent_pack"}), out);
  TEST_ERROR_MESSAGE(missing_root, ErrorCategory::validation, "content.missing_dependency", "absent_pack");
  TEST_CHECK(out == nullptr);

  // Empty profile resolves a valid empty graph deterministically.
  const auto empty_status = ct::content::resolve_content(catalog, make_profile("empty_profile", {}), out);
  TEST_OK(empty_status);
  TEST_CHECK(out != nullptr);
  TEST_CHECK(out->definition_count() == 0u);
  TEST_CHECK(out->packages().empty());
  TEST_CHECK(out->semantic_text().starts_with("ct-content-semantic-v1\ndefinitions=0\n"));
  TEST_CHECK(out->revision().starts_with("ct-content-v1-"));

  // Failed resolution preserves previously published valid content.
  std::shared_ptr<const ResolvedContent> existing;
  TEST_OK(ct::content::resolve_content(catalog, make_profile("valid_profile", {"dup_pack"}), existing));
  const std::shared_ptr<const ResolvedContent> snapshot_pointer = existing;
  const std::string snapshot_revision = existing->revision();
  const std::string snapshot_provenance = existing->provenance_text();
  const auto failed = ct::content::resolve_content(catalog, make_profile("failed_profile", {"absent_pack"}), existing);
  TEST_ERROR(failed, ErrorCategory::validation, "content.missing_dependency");
  TEST_CHECK(existing == snapshot_pointer);
  TEST_CHECK(existing->revision() == snapshot_revision);
  TEST_CHECK(existing->provenance_text() == snapshot_provenance);
  return true;
}

bool test_limits_and_structural_validation()
{
  // Per-package limits.
  {
    ContentLimits tight;
    tight.max_definitions_per_package = 1;
    PackageCatalog catalog(tight);
    ContentPackage package = make_package("limit_defs", "1.0.0", "alice", "limit.defs");
    package.definitions = {SyntheticDefinition{make_trait("limit.defs", "one", "One", 1)},
                           SyntheticDefinition{make_trait("limit.defs", "two", "Two", 2)}};
    TEST_ERROR_MESSAGE(catalog.add(package), ErrorCategory::resource_exhausted, "content.limit_exceeded",
                       "definition limit");
    TEST_CHECK(catalog.size() == 0u);

    ContentLimits namespace_limits;
    namespace_limits.max_namespaces_per_package = 1;
    PackageCatalog namespace_catalog(namespace_limits);
    ContentPackage namespaces = make_package("limit_ns", "1.0.0", "alice", "limit.ns1");
    namespaces.owned_namespaces.push_back(test_m3_support::make_namespace("limit.ns2"));
    TEST_ERROR_MESSAGE(namespace_catalog.add(namespaces), ErrorCategory::resource_exhausted, "content.limit_exceeded",
                       "owned namespace limit");

    ContentLimits dependency_limits;
    dependency_limits.max_dependencies_per_package = 1;
    PackageCatalog dependency_catalog(dependency_limits);
    ContentPackage dependencies = make_package("limit_deps", "1.0.0", "alice", "limit.deps");
    dependencies.dependencies.push_back(PackageDependency{make_package_id("dep_one"), make_constraint("any"), false});
    dependencies.dependencies.push_back(PackageDependency{make_package_id("dep_two"), make_constraint("any"), false});
    TEST_ERROR_MESSAGE(dependency_catalog.add(dependencies), ErrorCategory::resource_exhausted,
                       "content.limit_exceeded", "dependency limit");

    ContentLimits operation_limits;
    operation_limits.max_operations_per_package = 1;
    PackageCatalog operation_catalog(operation_limits);
    ContentPackage operations = make_package("limit_ops", "1.0.0", "alice", "limit.ops");
    operations.operations.push_back(ContentOperation{make_trait_id("target.ns", "one"), DisableOperation{}});
    operations.operations.push_back(ContentOperation{make_trait_id("target.ns", "two"), DisableOperation{}});
    TEST_ERROR_MESSAGE(operation_catalog.add(operations), ErrorCategory::resource_exhausted, "content.limit_exceeded",
                       "operation limit");
  }

  // Resolution limits.
  {
    ContentPackage first = make_package("first_limit", "1.0.0", "alice", "first.limit");
    first.definitions = {SyntheticDefinition{make_trait("first.limit", "one", "One", 1)}};
    ContentPackage second = make_package("second_limit", "1.0.0", "bob", "second.limit");
    second.definitions = {SyntheticDefinition{make_trait("second.limit", "two", "Two", 2)}};
    PackageCatalog catalog;
    TEST_OK(catalog.add(first));
    TEST_OK(catalog.add(second));

    ResolutionOptions options;
    options.limits.max_packages = 1;
    std::shared_ptr<const ResolvedContent> out;
    TEST_ERROR_MESSAGE(ct::content::resolve_content(
                         catalog, make_profile("package_limit", {"first_limit", "second_limit"}), out, options),
                       ErrorCategory::resource_exhausted, "content.limit_exceeded", "package limit");

    options = ResolutionOptions{};
    options.limits.max_total_definitions = 1;
    TEST_ERROR_MESSAGE(ct::content::resolve_content(
                         catalog, make_profile("definition_limit", {"first_limit", "second_limit"}), out, options),
                       ErrorCategory::resource_exhausted, "content.limit_exceeded", "definition limit");

    options = ResolutionOptions{};
    options.limits.max_total_references = 0;
    ContentPackage referenced = make_package("reference_limit", "1.0.0", "carol", "reference.limit");
    referenced.definitions = {SyntheticDefinition{make_trait("reference.limit", "target", "Target", 1)},
                              SyntheticDefinition{make_option("reference.limit", "holder", "Holder", 1,
                                                              make_trait_reference("reference.limit", "target"))}};
    PackageCatalog reference_catalog;
    TEST_OK(reference_catalog.add(referenced));
    TEST_ERROR_MESSAGE(ct::content::resolve_content(
                         reference_catalog, make_profile("reference_profile", {"reference_limit"}), out, options),
                       ErrorCategory::resource_exhausted, "content.limit_exceeded", "reference limit");

    options = ResolutionOptions{};
    options.limits.max_history_entries_per_definition = 1;
    ContentPackage base = make_package("history_base", "1.0.0", "alice", "history.ns");
    base.definitions = {SyntheticDefinition{make_trait("history.ns", "target", "Target", 1)}};
    ContentPackage modifier = make_package("history_mod", "1.0.0", "bob", "history.mod");
    modifier.dependencies.push_back(PackageDependency{make_package_id("history_base"), make_constraint("any"), false});
    modifier.operations.push_back(
      ContentOperation{make_trait_id("history.ns", "target"), SyntheticTraitOverlay{std::nullopt, 5}});
    PackageCatalog history_catalog;
    TEST_OK(history_catalog.add(base));
    TEST_OK(history_catalog.add(modifier));
    TEST_ERROR_MESSAGE(
      ct::content::resolve_content(history_catalog, make_profile("history_profile", {"history_mod"}), out, options),
      ErrorCategory::resource_exhausted, "content.limit_exceeded", "history");

    options = ResolutionOptions{};
    options.limits.max_history_entries_per_definition = 0;
    TEST_ERROR(ct::content::resolve_content(history_catalog, make_profile("history_base_profile", {"history_base"}),
                                            out, options),
               ErrorCategory::resource_exhausted, "content.limit_exceeded");
  }

  // Structural package validation rejects malformed labels, operations and origins.
  {
    PackageCatalog catalog;
    ContentPackage bad_label = make_package("label_pack", "1.0.0", "alice", "label.ns");
    bad_label.definitions = {SyntheticDefinition{make_trait("label.ns", "item", "", 1)}};
    TEST_ERROR(catalog.add(bad_label), ErrorCategory::validation, "content.invalid_label");

    ContentLimits label_limits;
    label_limits.max_label_length = 3;
    PackageCatalog label_catalog(label_limits);
    ContentPackage long_label = make_package("long_label", "1.0.0", "alice", "long.label");
    long_label.definitions = {SyntheticDefinition{make_trait("long.label", "item", "long", 1)}};
    TEST_ERROR(label_catalog.add(long_label), ErrorCategory::validation, "content.invalid_label");

    ContentPackage control_label = make_package("control_label", "1.0.0", "alice", "control.label");
    control_label.definitions = {SyntheticDefinition{make_trait("control.label", "item",
                                                                std::string("bad\x01"
                                                                            "label"),
                                                                1)}};
    TEST_ERROR(catalog.add(control_label), ErrorCategory::validation, "content.invalid_label");

    ContentPackage invalid_operation = make_package("op_pack", "1.0.0", "alice", "op.ns");
    invalid_operation.operations.push_back(
      ContentOperation{make_trait_id("op.ns", "target"), SyntheticTraitOverlay{std::nullopt, std::nullopt}});
    TEST_ERROR(catalog.add(invalid_operation), ErrorCategory::validation, "content.invalid_operation");

    ContentPackage empty_option_overlay = make_package("op_option_pack", "1.0.0", "alice", "op_option.ns");
    empty_option_overlay.operations.push_back(
      ContentOperation{make_option_id("op_option.ns", "target"),
                       SyntheticOptionOverlay{std::nullopt, std::nullopt, std::nullopt, false}});
    TEST_ERROR(catalog.add(empty_option_overlay), ErrorCategory::validation, "content.invalid_operation");

    ContentPackage contradictory_overlay = make_package("op_overlay_pack", "1.0.0", "alice", "op_overlay.ns");
    contradictory_overlay.operations.push_back(ContentOperation{
      make_option_id("op_overlay.ns", "target"),
      SyntheticOptionOverlay{std::nullopt, std::nullopt, make_trait_reference("op_overlay.ns", "trait"), true}});
    TEST_ERROR(catalog.add(contradictory_overlay), ErrorCategory::validation, "content.invalid_operation");

    ContentPackage invalid_target = make_package("invalid_target", "1.0.0", "alice", "invalid_target.ns");
    invalid_target.operations.push_back(ContentOperation{ContentId{}, DisableOperation{}});
    TEST_ERROR(catalog.add(invalid_target), ErrorCategory::validation, "content.invalid_identity");

    ContentPackage duplicate_operation = make_package("dup_op_pack", "1.0.0", "alice", "dup_op.ns");
    duplicate_operation.operations.push_back(
      ContentOperation{make_trait_id("dup_op.ns", "target"), DisableOperation{}});
    duplicate_operation.operations.push_back(ContentOperation{make_trait_id("dup_op.ns", "target"), RemoveOperation{}});
    TEST_ERROR(catalog.add(duplicate_operation), ErrorCategory::validation, "content.duplicate_operation");

    ContentPackage duplicate_dependency = make_package("dup_dep_pack", "1.0.0", "alice", "dup_dep.ns");
    duplicate_dependency.dependencies.push_back(
      PackageDependency{make_package_id("dep_a"), make_constraint("any"), false});
    duplicate_dependency.dependencies.push_back(
      PackageDependency{make_package_id("dep_a"), make_constraint(">=1.0.0"), true});
    TEST_ERROR(catalog.add(duplicate_dependency), ErrorCategory::validation, "content.duplicate_dependency");

    ContentPackage duplicate_namespace = make_package("dup_ns_pack", "1.0.0", "alice", "dup_ns.ns");
    duplicate_namespace.owned_namespaces.push_back(test_m3_support::make_namespace("dup_ns.ns"));
    TEST_ERROR(catalog.add(duplicate_namespace), ErrorCategory::validation, "content.duplicate_namespace");

    ContentPackage bad_origin = make_package("origin_pack", "1.0.0", "alice", "origin.ns");
    bad_origin.source_origin = ct::content::SourceOrigin{"converted", "../unsafe"};
    TEST_ERROR_MESSAGE(catalog.add(bad_origin), ErrorCategory::validation, "content.invalid_origin", "origin_pack");
  }
  return true;
}

} // namespace

int main()
{
  if (!test_valid_resolution_and_canonical_trace())
    return 1;
  if (!test_reference_diagnostics())
    return 2;
  if (!test_dependencies_cycles_and_deterministic_order())
    return 3;
  if (!test_package_duplicate_name_and_profile_errors())
    return 4;
  if (!test_limits_and_structural_validation())
    return 5;
  return 0;
}
