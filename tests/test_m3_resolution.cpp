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

using CT::Content::CompositionHistoryOperation;
using CT::Content::ContentDefinition;
using CT::Content::ContentID;
using CT::Content::ContentLimits;
using CT::Content::ContentOperation;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::ContentReference;
using CT::Content::DefinitionStatus;
using CT::Content::DisableOperation;
using CT::Content::PackageCatalog;
using CT::Content::PackageDependency;
using CT::Content::PackageID;
using CT::Content::RemoveOperation;
using CT::Content::ResolutionOptions;
using CT::Content::ResolvedContent;
using CT::Content::SyntheticOptionDefinition;
using CT::Content::SyntheticOptionOverlay;
using CT::Content::SyntheticOptionReplacement;
using CT::Content::SyntheticTraitDefinition;
using CT::Content::SyntheticTraitOverlay;
using CT::Content::SyntheticTraitReplacement;
using CT::Core::ErrorCategory;
using TestM3Support::MakeConstraint;
using TestM3Support::MakeContributor;
using TestM3Support::MakeFamily;
using TestM3Support::MakeOption;
using TestM3Support::MakeOptionID;
using TestM3Support::MakePackage;
using TestM3Support::MakePackageID;
using TestM3Support::MakeTrait;
using TestM3Support::MakeTraitID;
using TestM3Support::MakeTraitReference;
using TestM3Support::MakeVersion;

ContentProfile MakeProfile(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(MakePackageID(root));
  return profile;
}

bool TestValidResolutionAndCanonicalTrace()
{
  ContentPackage base = MakePackage("base_campaign", "1.2.0", "alice", "starlight.core");
  base.definitions.push_back(ContentDefinition{
    MakeOption("starlight.core", "starter", "Starter", 7, MakeTraitReference("starlight.core", "spark"))});
  base.definitions.push_back(ContentDefinition{MakeTrait("starlight.core", "spark", "Spark", 5)});

  ContentPackage expansion = MakePackage("expansion_pack", "2.0.0", "bob", "starlight.expansion");
  expansion.dependencies.push_back(PackageDependency{MakePackageID("base_campaign"), MakeConstraint(">=1.0.0"), false});
  expansion.definitions.push_back(ContentDefinition{
    MakeOption("starlight.expansion", "combo", "Combo", 9, MakeTraitReference("starlight.core", "spark"))});
  expansion.definitions.push_back(ContentDefinition{MakeTrait("starlight.expansion", "echo", "Echo", 3)});

  PackageCatalog catalog;
  TEST_OK(catalog.Add(base));
  TEST_OK(catalog.Add(expansion));
  TEST_CHECK(catalog.Size() == 2u);
  TEST_CHECK(catalog.Find(base.id) != nullptr);
  TEST_CHECK(catalog.Find(expansion.id) != nullptr);
  TEST_CHECK(catalog.Find(MakePackageID("absent_pack")) == nullptr);

  const ContentProfile profile = MakeProfile("starlight_demo", {"expansion_pack"});
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(CT::Content::ResolveContent(catalog, profile, content));
  TEST_CHECK(content != nullptr);
  TEST_CHECK(content->ProfileName() == "starlight_demo");
  TEST_CHECK(content->DefinitionCount() == 4u);
  TEST_CHECK(content->Definitions().size() == 4u);
  TEST_CHECK(content->Packages().size() == 2u);
  TEST_CHECK(content->Packages()[0].id == MakePackageID("base_campaign"));
  TEST_CHECK(content->Packages()[0].version == MakeVersion("1.2.0"));
  TEST_CHECK(content->Packages()[0].contributor == MakeContributor("alice"));
  TEST_CHECK(content->Packages()[1].id == MakePackageID("expansion_pack"));
  TEST_CHECK(content->Packages()[1].version == MakeVersion("2.0.0"));
  TEST_CHECK(content->Packages()[1].contributor == MakeContributor("bob"));
  TEST_CHECK(content->Packages()[1].dependencies.size() == 1u);
  TEST_CHECK(content->Packages()[1].dependencies[0].id == MakePackageID("base_campaign"));
  TEST_CHECK(content->Packages()[1].dependencies[0].selected);
  TEST_CHECK(!content->Packages()[1].dependencies[0].optional);

  const ContentID starterID = MakeOptionID("starlight.core", "starter");
  const ContentID sparkID = MakeTraitID("starlight.core", "spark");
  const ContentID comboID = MakeOptionID("starlight.expansion", "combo");
  const ContentID echoID = MakeTraitID("starlight.expansion", "echo");
  const std::vector<ContentID> expectedOrder{starterID, sparkID, comboID, echoID};
  TEST_CHECK(content->Definitions().size() == expectedOrder.size());
  for (std::size_t index = 0; index < expectedOrder.size(); ++index)
    TEST_CHECK(CT::Content::DefinitionID(content->Definitions()[index].definition) == expectedOrder[index]);

  const SyntheticTraitDefinition* spark = content->FindTrait(sparkID);
  TEST_CHECK(spark != nullptr);
  TEST_CHECK(spark->label == "Spark");
  TEST_CHECK(spark->magnitude == 5);
  const SyntheticOptionDefinition* starter = content->FindOption(starterID);
  TEST_CHECK(starter != nullptr);
  TEST_CHECK(starter->label == "Starter");
  TEST_CHECK(starter->value == 7);
  TEST_CHECK(starter->trait.has_value());
  TEST_CHECK(starter->trait->expectedFamily.Value() == "synthetic.trait");
  TEST_CHECK(starter->trait->target == sparkID);
  TEST_CHECK(content->FindTrait(starter->trait->target) == spark);
  TEST_CHECK(content->FindOption(sparkID) == nullptr);
  TEST_CHECK(content->FindTrait(starterID) == nullptr);
  TEST_CHECK(content->Find(MakeOptionID("starlight.expansion", "combo")) != nullptr);
  TEST_CHECK(content->Find(MakeTraitID("starlight.core", "absent")) == nullptr);
  TEST_CHECK(content->Find(ContentID{}) == nullptr);

  const auto* sparkProvenance = content->Provenance(sparkID);
  TEST_CHECK(sparkProvenance != nullptr);
  TEST_CHECK(sparkProvenance->status == DefinitionStatus::Resolved);
  TEST_CHECK(sparkProvenance->history.size() == 1u);
  TEST_CHECK(sparkProvenance->history[0].contributor == MakeContributor("alice"));
  TEST_CHECK(sparkProvenance->history[0].package == MakePackageID("base_campaign"));
  TEST_CHECK(sparkProvenance->history[0].version == MakeVersion("1.2.0"));
  TEST_CHECK(sparkProvenance->history[0].operation == CompositionHistoryOperation::Add);
  const auto* comboProvenance = content->Provenance(comboID);
  TEST_CHECK(comboProvenance != nullptr);
  TEST_CHECK(comboProvenance->history[0].contributor == MakeContributor("bob"));
  TEST_CHECK(comboProvenance->history[0].package == MakePackageID("expansion_pack"));
  TEST_CHECK(content->Provenance(MakeTraitID("starlight.core", "absent")) == nullptr);

  TEST_CHECK(content->Revision().starts_with("ct-content-v1-"));
  TEST_CHECK(content->Revision().size() == 30u);
  TEST_CHECK(content->SemanticFingerprint() != 0u);
  TEST_CHECK(content->ProvenanceFingerprint() != 0u);
  TEST_CHECK(content->SemanticFingerprint() != content->ProvenanceFingerprint());
  TEST_CHECK(content->SemanticText().starts_with("ct-content-semantic-v1\n"));
  TEST_CHECK(content->ProvenanceText().starts_with("ct-content-trace-v1\n"));

  // Semantic text excludes provenance, profile and package selection data.
  TEST_CHECK(content->SemanticText().find("alice") == std::string::npos);
  TEST_CHECK(content->SemanticText().find("bob") == std::string::npos);
  TEST_CHECK(content->SemanticText().find("base_campaign") == std::string::npos);
  TEST_CHECK(content->SemanticText().find("expansion_pack") == std::string::npos);
  TEST_CHECK(content->SemanticText().find("starlight_demo") == std::string::npos);
  TEST_CHECK(content->SemanticText().find("history") == std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("profile=starlight_demo") != std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("package id=base_campaign") != std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("contributor=alice") != std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("dependency package=expansion_pack target=base_campaign") !=
             std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("optional=0 selected=1") != std::string::npos);
  TEST_CHECK(content->ProvenanceText().find("operation=add") != std::string::npos);

  // Repeated resolution from equivalent inputs produces the same graph and traces.
  std::shared_ptr<const ResolvedContent> repeated;
  TEST_OK(CT::Content::ResolveContent(catalog, profile, repeated));
  TEST_CHECK(repeated != nullptr);
  TEST_CHECK(repeated->Revision() == content->Revision());
  TEST_CHECK(repeated->SemanticFingerprint() == content->SemanticFingerprint());
  TEST_CHECK(repeated->ProvenanceFingerprint() == content->ProvenanceFingerprint());
  TEST_CHECK(repeated->SemanticText() == content->SemanticText());
  TEST_CHECK(repeated->ProvenanceText() == content->ProvenanceText());
  TEST_CHECK(repeated->Packages() == content->Packages());
  TEST_CHECK(repeated->Definitions() == content->Definitions());
  TEST_CHECK(repeated->ProvenanceRecords() == content->ProvenanceRecords());
  return true;
}

bool TestReferenceDiagnostics()
{
  // Missing target identity.
  {
    ContentPackage package = MakePackage("alpha_pack", "1.0.0", "alice", "alpha.one");
    package.definitions.push_back(
      ContentDefinition{MakeOption("alpha.one", "broken", "Broken", 1, MakeTraitReference("alpha.two", "missing"))});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = CT::Content::ResolveContent(catalog, MakeProfile("alpha_profile", {"alpha_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::Validation, "content.reference_unresolved",
                       "alpha.one:synthetic.option/broken");
    TEST_CHECK(status.Diagnostics().front().message.find("alpha.two:synthetic.trait/missing") != std::string::npos);
    TEST_CHECK(status.Diagnostics().front().message.find("alpha_pack") != std::string::npos);
    TEST_CHECK(status.Diagnostics().front().message.find("alice") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Declared expected family does not match the target identity family.
  {
    ContentPackage package = MakePackage("family_pack", "1.0.0", "alice", "family.ns");
    package.definitions.push_back(ContentDefinition{MakeOption("family.ns", "other", "Other", 1)});
    package.definitions.push_back(ContentDefinition{
      MakeOption("family.ns", "subject", "Subject", 2,
                 ContentReference{MakeFamily("synthetic.trait"), MakeOptionID("family.ns", "other")})});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = CT::Content::ResolveContent(catalog, MakeProfile("family_profile", {"family_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::Validation, "content.reference_family_mismatch",
                       "family.ns:synthetic.option/subject");
    TEST_CHECK(status.Diagnostics().front().message.find("synthetic.trait") != std::string::npos);
    TEST_CHECK(status.Diagnostics().front().message.find("synthetic.option") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Synthetic option trait references must declare the synthetic.trait family.
  {
    ContentPackage package = MakePackage("schema_pack", "1.0.0", "alice", "schema.ns");
    package.definitions.push_back(ContentDefinition{MakeOption("schema.ns", "other", "Other", 1)});
    package.definitions.push_back(ContentDefinition{
      MakeOption("schema.ns", "subject", "Subject", 2,
                 ContentReference{MakeFamily("synthetic.option"), MakeOptionID("schema.ns", "other")})});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(package));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = CT::Content::ResolveContent(catalog, MakeProfile("schema_profile", {"schema_pack"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::Validation, "content.reference_family_mismatch",
                       "require family 'synthetic.trait'");
    TEST_CHECK(out == nullptr);
  }

  // Target exists but belongs to a package that is not a declared dependency.
  {
    ContentPackage alpha = MakePackage("alpha_pack", "1.0.0", "alice", "alpha.one");
    alpha.definitions.push_back(
      ContentDefinition{MakeOption("alpha.one", "viewer", "Viewer", 1, MakeTraitReference("beta.one", "secret"))});
    ContentPackage beta = MakePackage("beta_pack", "1.0.0", "bob", "beta.one");
    beta.definitions.push_back(ContentDefinition{MakeTrait("beta.one", "secret", "Secret", 4)});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(alpha));
    TEST_OK(catalog.Add(beta));

    std::shared_ptr<const ResolvedContent> out;
    const auto hiddenStatus =
      CT::Content::ResolveContent(catalog, MakeProfile("hidden_profile", {"alpha_pack", "beta_pack"}), out);
    TEST_ERROR_MESSAGE(hiddenStatus, ErrorCategory::Validation, "content.reference_not_visible",
                       "alpha.one:synthetic.option/viewer");
    TEST_CHECK(hiddenStatus.Diagnostics().front().message.find("beta_pack") != std::string::npos);
    TEST_CHECK(out == nullptr);

    const auto absentStatus = CT::Content::ResolveContent(catalog, MakeProfile("alpha_profile", {"alpha_pack"}), out);
    TEST_ERROR(absentStatus, ErrorCategory::Validation, "content.reference_unresolved");
    TEST_CHECK(out == nullptr);
  }

  // Structurally invalid reference values are rejected during package validation.
  {
    ContentPackage package = MakePackage("shape_pack", "1.0.0", "alice", "shape.ns");
    package.definitions.push_back(ContentDefinition{MakeOption("shape.ns", "bad", "Bad", 1, ContentReference{})});
    PackageCatalog catalog;
    TEST_ERROR(catalog.Add(package), ErrorCategory::Validation, "content.invalid_reference");
    TEST_CHECK(catalog.Size() == 0u);

    ContentPackage operationPackage = MakePackage("operation_pack", "1.0.0", "alice", "operation.ns");
    operationPackage.operations.push_back(
      ContentOperation{MakeOptionID("shape.ns", "target"), SyntheticOptionReplacement{"Label", 1, ContentReference{}}});
    TEST_ERROR(catalog.Add(operationPackage), ErrorCategory::Validation, "content.invalid_reference");
    TEST_CHECK(catalog.Size() == 0u);
  }

  // Disabled target referenced by an active definition.
  {
    ContentPackage base = MakePackage("core_pack", "1.0.0", "alice", "core.ns");
    base.definitions.push_back(ContentDefinition{MakeTrait("core.ns", "target", "Target", 1)});
    base.definitions.push_back(
      ContentDefinition{MakeOption("core.ns", "holder", "Holder", 1, MakeTraitReference("core.ns", "target"))});
    ContentPackage overridePackage = MakePackage("override_pack", "1.0.0", "bob", "override.ns");
    overridePackage.dependencies.push_back(
      PackageDependency{MakePackageID("core_pack"), MakeConstraint(">=1.0.0"), false});
    overridePackage.operations.push_back(ContentOperation{MakeTraitID("core.ns", "target"), DisableOperation{}});
    PackageCatalog disabledCatalog;
    TEST_OK(disabledCatalog.Add(base));
    TEST_OK(disabledCatalog.Add(overridePackage));

    std::shared_ptr<const ResolvedContent> out;
    const auto disabledStatus =
      CT::Content::ResolveContent(disabledCatalog, MakeProfile("disabled_profile", {"override_pack"}), out);
    TEST_ERROR_MESSAGE(disabledStatus, ErrorCategory::Validation, "content.reference_disabled",
                       "core.ns:synthetic.option/holder");
    TEST_CHECK(disabledStatus.Diagnostics().front().message.find("core.ns:synthetic.trait/target") !=
               std::string::npos);
    TEST_CHECK(out == nullptr);

    ContentPackage removePackage = overridePackage;
    removePackage.operations[0] = ContentOperation{MakeTraitID("core.ns", "target"), RemoveOperation{}};
    PackageCatalog removedCatalog;
    TEST_OK(removedCatalog.Add(base));
    TEST_OK(removedCatalog.Add(removePackage));
    const auto removedStatus =
      CT::Content::ResolveContent(removedCatalog, MakeProfile("removed_profile", {"override_pack"}), out);
    TEST_ERROR_MESSAGE(removedStatus, ErrorCategory::Validation, "content.reference_removed",
                       "core.ns:synthetic.option/holder");
    TEST_CHECK(out == nullptr);
  }
  return true;
}

bool TestDependenciesCyclesAndDeterministicOrder()
{
  // Missing required dependency fails with package, contributor and constraint context.
  {
    ContentPackage root = MakePackage("root_pkg", "1.0.0", "carol", "root.ns");
    root.dependencies.push_back(PackageDependency{MakePackageID("missing_dep"), MakeConstraint(">=1.0.0"), false});
    root.definitions.push_back(ContentDefinition{MakeTrait("root.ns", "item", "Item", 1)});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto status = CT::Content::ResolveContent(catalog, MakeProfile("root_profile", {"root_pkg"}), out);
    TEST_ERROR_MESSAGE(status, ErrorCategory::Validation, "content.missing_dependency", "missing_dep");
    TEST_CHECK(status.Diagnostics().front().message.find("root_pkg") != std::string::npos);
    TEST_CHECK(status.Diagnostics().front().message.find("carol") != std::string::npos);
    TEST_CHECK(status.Diagnostics().front().message.find(">=1.0.0") != std::string::npos);
    TEST_CHECK(out == nullptr);
  }

  // Absent optional dependency is skipped and recorded as unselected.
  {
    ContentPackage root = MakePackage("optional_root", "1.0.0", "carol", "optional.ns");
    root.dependencies.push_back(PackageDependency{MakePackageID("optional_absent"), MakeConstraint(">=1.0.0"), true});
    root.definitions.push_back(ContentDefinition{MakeTrait("optional.ns", "item", "Item", 1)});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(root));
    std::shared_ptr<const ResolvedContent> out;
    TEST_OK(CT::Content::ResolveContent(catalog, MakeProfile("optional_profile", {"optional_root"}), out));
    TEST_CHECK(out != nullptr);
    TEST_CHECK(out->Packages().size() == 1u);
    TEST_CHECK(out->Packages()[0].dependencies.size() == 1u);
    TEST_CHECK(out->Packages()[0].dependencies[0].optional);
    TEST_CHECK(!out->Packages()[0].dependencies[0].selected);
    TEST_CHECK(out->ProvenanceText().find("optional=1 selected=0") != std::string::npos);
  }

  // Required version mismatch and present-but-incompatible optional dependency fail explicitly.
  {
    ContentPackage dependency = MakePackage("dep_pkg", "1.5.0", "dave", "dep.ns");
    dependency.definitions.push_back(ContentDefinition{MakeTrait("dep.ns", "thing", "Thing", 1)});
    ContentPackage root = MakePackage("version_root", "1.0.0", "carol", "version.ns");
    root.dependencies.push_back(PackageDependency{MakePackageID("dep_pkg"), MakeConstraint(">=2.0.0"), false});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(dependency));
    TEST_OK(catalog.Add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto mismatch = CT::Content::ResolveContent(catalog, MakeProfile("version_profile", {"version_root"}), out);
    TEST_ERROR_MESSAGE(mismatch, ErrorCategory::Validation, "content.dependency_version_mismatch", "dep_pkg");
    TEST_CHECK(mismatch.Diagnostics().front().message.find("1.5.0") != std::string::npos);
    TEST_CHECK(mismatch.Diagnostics().front().message.find(">=2.0.0") != std::string::npos);
    TEST_CHECK(out == nullptr);

    ContentPackage optionalRoot = root;
    optionalRoot.id = MakePackageID("optional_version_root");
    optionalRoot.ownedNamespaces = {TestM3Support::MakeNamespace("optional_version.ns")};
    optionalRoot.definitions = {ContentDefinition{MakeTrait("optional_version.ns", "item", "Item", 1)}};
    optionalRoot.dependencies[0].optional = true;
    TEST_OK(catalog.Add(optionalRoot));
    const auto optionalMismatch =
      CT::Content::ResolveContent(catalog, MakeProfile("optional_version_profile", {"optional_version_root"}), out);
    TEST_ERROR(optionalMismatch, ErrorCategory::Validation, "content.dependency_version_mismatch");
    TEST_CHECK(out == nullptr);
  }

  // Present optional dependency satisfying its constraint is selected transitively.
  {
    ContentPackage dependency = MakePackage("optional_dep", "1.5.0", "dave", "optional_dep.ns");
    dependency.definitions.push_back(ContentDefinition{MakeTrait("optional_dep.ns", "thing", "Thing", 1)});
    ContentPackage root = MakePackage("optional_present", "1.0.0", "carol", "optional_present.ns");
    root.dependencies.push_back(PackageDependency{MakePackageID("optional_dep"), MakeConstraint(">=1.0.0"), true});
    root.definitions.push_back(ContentDefinition{
      MakeOption("optional_present.ns", "uses", "Uses", 1, MakeTraitReference("optional_dep.ns", "thing"))});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(dependency));
    TEST_OK(catalog.Add(root));
    std::shared_ptr<const ResolvedContent> out;
    TEST_OK(CT::Content::ResolveContent(catalog, MakeProfile("optional_present_profile", {"optional_present"}), out));
    TEST_CHECK(out->Packages().size() == 2u);
    TEST_CHECK(out->Packages()[0].id == MakePackageID("optional_dep"));
    TEST_CHECK(out->Packages()[1].dependencies[0].selected);
    TEST_CHECK(out->Find(MakeOptionID("optional_present.ns", "uses")) != nullptr);
    TEST_CHECK(out->ProvenanceText().find("optional=1 selected=1") != std::string::npos);
  }

  // Explicit dependency cycle produces a deterministic cycle path.
  {
    ContentPackage a = MakePackage("cycle_a", "1.0.0", "alice", "cycle.a");
    a.dependencies.push_back(PackageDependency{MakePackageID("cycle_b"), MakeConstraint(">=1.0.0"), false});
    ContentPackage b = MakePackage("cycle_b", "1.0.0", "bob", "cycle.b");
    b.dependencies.push_back(PackageDependency{MakePackageID("cycle_c"), MakeConstraint(">=1.0.0"), false});
    ContentPackage c = MakePackage("cycle_c", "1.0.0", "carol", "cycle.c");
    c.dependencies.push_back(PackageDependency{MakePackageID("cycle_a"), MakeConstraint(">=1.0.0"), false});
    PackageCatalog catalog;
    TEST_OK(catalog.Add(a));
    TEST_OK(catalog.Add(b));
    TEST_OK(catalog.Add(c));
    std::shared_ptr<const ResolvedContent> out;
    const auto first = CT::Content::ResolveContent(catalog, MakeProfile("cycle_profile", {"cycle_a"}), out);
    TEST_ERROR_MESSAGE(first, ErrorCategory::Validation, "content.dependency_cycle",
                       "cycle_a -> cycle_b -> cycle_c -> cycle_a");
    TEST_CHECK(out == nullptr);
    const auto second = CT::Content::ResolveContent(catalog, MakeProfile("cycle_profile", {"cycle_c", "cycle_a"}), out);
    TEST_ERROR_MESSAGE(second, ErrorCategory::Validation, "content.dependency_cycle",
                       "cycle_a -> cycle_b -> cycle_c -> cycle_a");
    TEST_CHECK(first.Diagnostics().front().message == second.Diagnostics().front().message);
  }

  // Equivalent inputs under different enumeration orders resolve to identical content.
  {
    auto build = [](bool reversed)
    {
      ContentPackage leaf = MakePackage("leaf_pkg", "1.0.0", "leaf_author", "leaf.ns");
      leaf.ownedNamespaces = {TestM3Support::MakeNamespace(reversed ? "leaf.aux" : "leaf.ns"),
                              TestM3Support::MakeNamespace(reversed ? "leaf.ns" : "leaf.aux")};
      leaf.definitions = {ContentDefinition{MakeTrait("leaf.ns", "root", "Root", 1)}};

      ContentPackage base = MakePackage("base_campaign", "1.2.0", "alice", "base.ns");
      base.ownedNamespaces = {TestM3Support::MakeNamespace(reversed ? "base.aux" : "base.ns"),
                              TestM3Support::MakeNamespace(reversed ? "base.ns" : "base.aux")};
      base.dependencies.push_back(PackageDependency{MakePackageID("leaf_pkg"), MakeConstraint(">=1.0.0"), false});
      const ContentDefinition starter{
        MakeOption("base.ns", "starter", "Starter", 7, MakeTraitReference("base.ns", "spark"))};
      const ContentDefinition spark{MakeTrait("base.ns", "spark", "Spark", 5)};
      if (reversed)
        base.definitions = {starter, spark};
      else
        base.definitions = {spark, starter};

      ContentPackage expansion = MakePackage("expansion_pack", "2.0.0", "bob", "exp.ns");
      expansion.ownedNamespaces = {TestM3Support::MakeNamespace(reversed ? "exp.aux" : "exp.ns"),
                                   TestM3Support::MakeNamespace(reversed ? "exp.ns" : "exp.aux")};
      const PackageDependency baseDependency{MakePackageID("base_campaign"), MakeConstraint(">=1.0.0"), false};
      const PackageDependency leafDependency{MakePackageID("leaf_pkg"), MakeConstraint(">=1.0.0"), false};
      if (reversed)
        expansion.dependencies = {leafDependency, baseDependency};
      else
        expansion.dependencies = {baseDependency, leafDependency};
      expansion.definitions = {
        ContentDefinition{MakeOption("exp.ns", "combo", "Combo", 9, MakeTraitReference("base.ns", "spark"))},
        ContentDefinition{MakeTrait("exp.ns", "echo", "Echo", 3)}};
      if (reversed)
        std::swap(expansion.definitions[0], expansion.definitions[1]);

      ContentPackage side = MakePackage("side_pack", "1.0.0", "side_author", "side.ns");
      side.dependencies.push_back(PackageDependency{MakePackageID("leaf_pkg"), MakeConstraint(">=1.0.0"), false});
      side.definitions = {ContentDefinition{MakeTrait("side.ns", "marker", "Marker", 1)}};

      PackageCatalog catalog;
      if (reversed)
      {
        TestM3Support::RequireOk(catalog.Add(expansion), "add expansion");
        TestM3Support::RequireOk(catalog.Add(base), "add base");
        TestM3Support::RequireOk(catalog.Add(leaf), "add leaf");
        TestM3Support::RequireOk(catalog.Add(side), "add side");
      }
      else
      {
        TestM3Support::RequireOk(catalog.Add(leaf), "add leaf");
        TestM3Support::RequireOk(catalog.Add(base), "add base");
        TestM3Support::RequireOk(catalog.Add(expansion), "add expansion");
        TestM3Support::RequireOk(catalog.Add(side), "add side");
      }
      ContentProfile profile = MakeProfile("permuted_profile", {"expansion_pack", "side_pack"});
      if (reversed)
        std::swap(profile.packages[0], profile.packages[1]);
      return std::pair<PackageCatalog, ContentProfile>{std::move(catalog), std::move(profile)};
    };

    auto firstInputs = build(false);
    auto secondInputs = build(true);
    std::shared_ptr<const ResolvedContent> first;
    std::shared_ptr<const ResolvedContent> second;
    TEST_OK(CT::Content::ResolveContent(firstInputs.first, firstInputs.second, first));
    TEST_OK(CT::Content::ResolveContent(secondInputs.first, secondInputs.second, second));
    TEST_CHECK(first != nullptr);
    TEST_CHECK(second != nullptr);
    TEST_CHECK(first->Revision() == second->Revision());
    TEST_CHECK(first->SemanticFingerprint() == second->SemanticFingerprint());
    TEST_CHECK(first->ProvenanceFingerprint() == second->ProvenanceFingerprint());
    TEST_CHECK(first->SemanticText() == second->SemanticText());
    TEST_CHECK(first->ProvenanceText() == second->ProvenanceText());
    TEST_CHECK(first->Packages() == second->Packages());
    TEST_CHECK(first->Definitions() == second->Definitions());
    TEST_CHECK(first->ProvenanceRecords() == second->ProvenanceRecords());
    TEST_CHECK(first->Packages().size() == 4u);
    TEST_CHECK(first->Packages()[0].id == MakePackageID("leaf_pkg"));
    TEST_CHECK(first->Packages()[1].id == MakePackageID("base_campaign"));
    TEST_CHECK(first->Packages()[2].id == MakePackageID("expansion_pack"));
    TEST_CHECK(first->Packages()[3].id == MakePackageID("side_pack"));
    TEST_CHECK(first->Packages()[1].ownedNamespaces.size() == 2u);
    TEST_CHECK(first->Packages()[1].ownedNamespaces[0].Value() == "base.aux");
    TEST_CHECK(first->Packages()[1].ownedNamespaces[1].Value() == "base.ns");
    TEST_CHECK(first->Packages()[2].dependencies.size() == 2u);
    TEST_CHECK(first->Packages()[2].dependencies[0].id == MakePackageID("base_campaign"));
    TEST_CHECK(first->Packages()[2].dependencies[1].id == MakePackageID("leaf_pkg"));
  }

  // Deterministic missing-dependency diagnostics do not depend on catalog insertion order.
  {
    ContentPackage root = MakePackage("diag_root", "1.0.0", "diagnostic_author", "diag.ns");
    root.dependencies.push_back(PackageDependency{MakePackageID("diag_missing"), MakeConstraint(">=1.0.0"), false});
    ContentPackage unrelated = MakePackage("unrelated", "1.0.0", "other_author", "unrelated.ns");
    PackageCatalog firstCatalog;
    TEST_OK(firstCatalog.Add(root));
    TEST_OK(firstCatalog.Add(unrelated));
    PackageCatalog secondCatalog;
    TEST_OK(secondCatalog.Add(unrelated));
    TEST_OK(secondCatalog.Add(root));
    std::shared_ptr<const ResolvedContent> out;
    const auto first = CT::Content::ResolveContent(firstCatalog, MakeProfile("diag_profile", {"diag_root"}), out);
    const auto second = CT::Content::ResolveContent(secondCatalog, MakeProfile("diag_profile", {"diag_root"}), out);
    TEST_ERROR(first, ErrorCategory::Validation, "content.missing_dependency");
    TEST_ERROR(second, ErrorCategory::Validation, "content.missing_dependency");
    TEST_CHECK(first.Diagnostics().front().message == second.Diagnostics().front().message);
  }
  return true;
}

bool TestPackageDuplicateNameAndProfileErrors()
{
  ContentPackage package = MakePackage("dup_pack", "1.0.0", "alice", "dup.ns");
  package.definitions = {ContentDefinition{MakeTrait("dup.ns", "item", "Item", 1)}};
  PackageCatalog catalog;
  TEST_OK(catalog.Add(package));
  ContentPackage duplicate = package;
  duplicate.version = MakeVersion("9.0.0");
  TEST_ERROR_MESSAGE(catalog.Add(duplicate), ErrorCategory::Validation, "content.duplicate_package", "dup_pack");
  TEST_CHECK(catalog.Size() == 1u);
  TEST_CHECK(catalog.Find(package.id)->version == MakeVersion("1.0.0"));

  ContentPackage duplicateDefinition = MakePackage("dup_def_pack", "1.0.0", "alice", "dup_def.ns");
  const ContentDefinition definition{MakeTrait("dup_def.ns", "item", "Item", 1)};
  duplicateDefinition.definitions = {definition, definition};
  TEST_ERROR_MESSAGE(catalog.Add(duplicateDefinition), ErrorCategory::Validation, "content.duplicate_definition",
                     "dup_def.ns:synthetic.trait/item");
  TEST_CHECK(catalog.Size() == 1u);

  ContentPackage notOwned = MakePackage("owner_pack", "1.0.0", "alice", "owned.ns");
  notOwned.definitions = {ContentDefinition{MakeTrait("other.ns", "item", "Item", 1)}};
  TEST_ERROR_MESSAGE(catalog.Add(notOwned), ErrorCategory::Validation, "content.identity_not_owned", "other.ns");
  TEST_CHECK(catalog.Size() == 1u);

  ContentPackage wrongFamily = MakePackage("family_def_pack", "1.0.0", "alice", "family_def.ns");
  SyntheticTraitDefinition mismatched = MakeTrait("family_def.ns", "item", "Item", 1);
  mismatched.id = MakeOptionID("family_def.ns", "item");
  wrongFamily.definitions = {ContentDefinition{mismatched}};
  TEST_ERROR_MESSAGE(catalog.Add(wrongFamily), ErrorCategory::Validation, "content.definition_family_mismatch",
                     "family_def.ns:synthetic.option/item");
  TEST_CHECK(catalog.Size() == 1u);

  ContentPackage firstConflict = MakePackage("conflict_one", "1.0.0", "alice", "shared.ns");
  firstConflict.definitions = {ContentDefinition{MakeTrait("shared.ns", "one", "One", 1)}};
  ContentPackage secondConflict = MakePackage("conflict_two", "1.0.0", "bob", "shared.ns");
  secondConflict.definitions = {ContentDefinition{MakeTrait("shared.ns", "two", "Two", 2)}};
  PackageCatalog conflictCatalog;
  TEST_OK(conflictCatalog.Add(firstConflict));
  TEST_OK(conflictCatalog.Add(secondConflict));
  std::shared_ptr<const ResolvedContent> out;
  const auto conflictStatus = CT::Content::ResolveContent(
    conflictCatalog, MakeProfile("conflict_profile", {"conflict_one", "conflict_two"}), out);
  TEST_ERROR_MESSAGE(conflictStatus, ErrorCategory::Validation, "content.namespace_conflict", "shared.ns");
  TEST_CHECK(conflictStatus.Diagnostics().front().message.find("conflict_one") != std::string::npos);
  TEST_CHECK(conflictStatus.Diagnostics().front().message.find("conflict_two") != std::string::npos);
  TEST_CHECK(out == nullptr);
  TEST_OK(CT::Content::ResolveContent(conflictCatalog, MakeProfile("one_profile", {"conflict_one"}), out));
  TEST_CHECK(out != nullptr);
  TEST_CHECK(out->DefinitionCount() == 1u);

  // Profile validation failures.
  out.reset();
  const auto badName = CT::Content::ResolveContent(catalog, ContentProfile{"BadProfile", {package.id}}, out);
  TEST_ERROR(badName, ErrorCategory::Validation, "content.invalid_profile");
  TEST_CHECK(out == nullptr);

  const auto duplicateRoot =
    CT::Content::ResolveContent(catalog, MakeProfile("dup_root", {"dup_pack", "dup_pack"}), out);
  TEST_ERROR_MESSAGE(duplicateRoot, ErrorCategory::Validation, "content.invalid_profile", "dup_pack");
  TEST_CHECK(out == nullptr);

  ContentProfile invalidRoot;
  invalidRoot.name = "invalid_root";
  invalidRoot.packages.push_back(PackageID{});
  TEST_ERROR(CT::Content::ResolveContent(catalog, invalidRoot, out), ErrorCategory::Validation,
             "content.invalid_profile");
  TEST_CHECK(out == nullptr);

  const auto missingRoot = CT::Content::ResolveContent(catalog, MakeProfile("missing_root", {"absent_pack"}), out);
  TEST_ERROR_MESSAGE(missingRoot, ErrorCategory::Validation, "content.missing_dependency", "absent_pack");
  TEST_CHECK(out == nullptr);

  // Empty profile resolves a valid empty graph deterministically.
  const auto emptyStatus = CT::Content::ResolveContent(catalog, MakeProfile("empty_profile", {}), out);
  TEST_OK(emptyStatus);
  TEST_CHECK(out != nullptr);
  TEST_CHECK(out->DefinitionCount() == 0u);
  TEST_CHECK(out->Packages().empty());
  TEST_CHECK(out->SemanticText().starts_with("ct-content-semantic-v1\ndefinitions=0\n"));
  TEST_CHECK(out->Revision().starts_with("ct-content-v1-"));

  // Failed resolution preserves previously published valid content.
  std::shared_ptr<const ResolvedContent> existing;
  TEST_OK(CT::Content::ResolveContent(catalog, MakeProfile("valid_profile", {"dup_pack"}), existing));
  const std::shared_ptr<const ResolvedContent> snapshotPointer = existing;
  const std::string snapshotRevision = existing->Revision();
  const std::string snapshotProvenance = existing->ProvenanceText();
  const auto failed = CT::Content::ResolveContent(catalog, MakeProfile("failed_profile", {"absent_pack"}), existing);
  TEST_ERROR(failed, ErrorCategory::Validation, "content.missing_dependency");
  TEST_CHECK(existing == snapshotPointer);
  TEST_CHECK(existing->Revision() == snapshotRevision);
  TEST_CHECK(existing->ProvenanceText() == snapshotProvenance);
  return true;
}

bool TestLimitsAndStructuralValidation()
{
  // Per-package limits.
  {
    ContentLimits tight;
    tight.maxDefinitionsPerPackage = 1;
    PackageCatalog catalog(tight);
    ContentPackage package = MakePackage("limit_defs", "1.0.0", "alice", "limit.defs");
    package.definitions = {ContentDefinition{MakeTrait("limit.defs", "one", "One", 1)},
                           ContentDefinition{MakeTrait("limit.defs", "two", "Two", 2)}};
    TEST_ERROR_MESSAGE(catalog.Add(package), ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                       "definition limit");
    TEST_CHECK(catalog.Size() == 0u);

    ContentLimits namespaceLimits;
    namespaceLimits.maxNamespacesPerPackage = 1;
    PackageCatalog namespaceCatalog(namespaceLimits);
    ContentPackage namespaces = MakePackage("limit_ns", "1.0.0", "alice", "limit.ns1");
    namespaces.ownedNamespaces.push_back(TestM3Support::MakeNamespace("limit.ns2"));
    TEST_ERROR_MESSAGE(namespaceCatalog.Add(namespaces), ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                       "owned namespace limit");

    ContentLimits dependencyLimits;
    dependencyLimits.maxDependenciesPerPackage = 1;
    PackageCatalog dependencyCatalog(dependencyLimits);
    ContentPackage dependencies = MakePackage("limit_deps", "1.0.0", "alice", "limit.deps");
    dependencies.dependencies.push_back(PackageDependency{MakePackageID("dep_one"), MakeConstraint("any"), false});
    dependencies.dependencies.push_back(PackageDependency{MakePackageID("dep_two"), MakeConstraint("any"), false});
    TEST_ERROR_MESSAGE(dependencyCatalog.Add(dependencies), ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                       "dependency limit");

    ContentLimits operationLimits;
    operationLimits.maxOperationsPerPackage = 1;
    PackageCatalog operationCatalog(operationLimits);
    ContentPackage operations = MakePackage("limit_ops", "1.0.0", "alice", "limit.ops");
    operations.operations.push_back(ContentOperation{MakeTraitID("target.ns", "one"), DisableOperation{}});
    operations.operations.push_back(ContentOperation{MakeTraitID("target.ns", "two"), DisableOperation{}});
    TEST_ERROR_MESSAGE(operationCatalog.Add(operations), ErrorCategory::ResourceExhausted, "content.limit_exceeded",
                       "operation limit");
  }

  // Resolution limits.
  {
    ContentPackage first = MakePackage("first_limit", "1.0.0", "alice", "first.limit");
    first.definitions = {ContentDefinition{MakeTrait("first.limit", "one", "One", 1)}};
    ContentPackage second = MakePackage("second_limit", "1.0.0", "bob", "second.limit");
    second.definitions = {ContentDefinition{MakeTrait("second.limit", "two", "Two", 2)}};
    PackageCatalog catalog;
    TEST_OK(catalog.Add(first));
    TEST_OK(catalog.Add(second));

    ResolutionOptions options;
    options.limits.maxPackages = 1;
    std::shared_ptr<const ResolvedContent> out;
    TEST_ERROR_MESSAGE(
      CT::Content::ResolveContent(catalog, MakeProfile("package_limit", {"first_limit", "second_limit"}), out, options),
      ErrorCategory::ResourceExhausted, "content.limit_exceeded", "package limit");

    options = ResolutionOptions{};
    options.limits.maxTotalDefinitions = 1;
    TEST_ERROR_MESSAGE(CT::Content::ResolveContent(
                         catalog, MakeProfile("definition_limit", {"first_limit", "second_limit"}), out, options),
                       ErrorCategory::ResourceExhausted, "content.limit_exceeded", "definition limit");

    options = ResolutionOptions{};
    options.limits.maxTotalReferences = 0;
    ContentPackage referenced = MakePackage("reference_limit", "1.0.0", "carol", "reference.limit");
    referenced.definitions = {ContentDefinition{MakeTrait("reference.limit", "target", "Target", 1)},
                              ContentDefinition{MakeOption("reference.limit", "holder", "Holder", 1,
                                                           MakeTraitReference("reference.limit", "target"))}};
    PackageCatalog referenceCatalog;
    TEST_OK(referenceCatalog.Add(referenced));
    TEST_ERROR_MESSAGE(CT::Content::ResolveContent(referenceCatalog,
                                                   MakeProfile("reference_profile", {"reference_limit"}), out, options),
                       ErrorCategory::ResourceExhausted, "content.limit_exceeded", "reference limit");

    options = ResolutionOptions{};
    options.limits.maxHistoryEntriesPerDefinition = 1;
    ContentPackage base = MakePackage("history_base", "1.0.0", "alice", "history.ns");
    base.definitions = {ContentDefinition{MakeTrait("history.ns", "target", "Target", 1)}};
    ContentPackage modifier = MakePackage("history_mod", "1.0.0", "bob", "history.mod");
    modifier.dependencies.push_back(PackageDependency{MakePackageID("history_base"), MakeConstraint("any"), false});
    modifier.operations.push_back(
      ContentOperation{MakeTraitID("history.ns", "target"), SyntheticTraitOverlay{std::nullopt, 5}});
    PackageCatalog historyCatalog;
    TEST_OK(historyCatalog.Add(base));
    TEST_OK(historyCatalog.Add(modifier));
    TEST_ERROR_MESSAGE(
      CT::Content::ResolveContent(historyCatalog, MakeProfile("history_profile", {"history_mod"}), out, options),
      ErrorCategory::ResourceExhausted, "content.limit_exceeded", "history");

    options = ResolutionOptions{};
    options.limits.maxHistoryEntriesPerDefinition = 0;
    TEST_ERROR(
      CT::Content::ResolveContent(historyCatalog, MakeProfile("history_base_profile", {"history_base"}), out, options),
      ErrorCategory::ResourceExhausted, "content.limit_exceeded");
  }

  // Structural package validation rejects malformed labels, operations and origins.
  {
    PackageCatalog catalog;
    ContentPackage badLabel = MakePackage("label_pack", "1.0.0", "alice", "label.ns");
    badLabel.definitions = {ContentDefinition{MakeTrait("label.ns", "item", "", 1)}};
    TEST_ERROR(catalog.Add(badLabel), ErrorCategory::Validation, "content.invalid_label");

    ContentLimits labelLimits;
    labelLimits.maxLabelLength = 3;
    PackageCatalog labelCatalog(labelLimits);
    ContentPackage longLabel = MakePackage("long_label", "1.0.0", "alice", "long.label");
    longLabel.definitions = {ContentDefinition{MakeTrait("long.label", "item", "long", 1)}};
    TEST_ERROR(labelCatalog.Add(longLabel), ErrorCategory::Validation, "content.invalid_label");

    ContentPackage controlLabel = MakePackage("control_label", "1.0.0", "alice", "control.label");
    controlLabel.definitions = {ContentDefinition{MakeTrait("control.label", "item",
                                                            std::string("bad\x01"
                                                                        "label"),
                                                            1)}};
    TEST_ERROR(catalog.Add(controlLabel), ErrorCategory::Validation, "content.invalid_label");

    ContentPackage invalidOperation = MakePackage("op_pack", "1.0.0", "alice", "op.ns");
    invalidOperation.operations.push_back(
      ContentOperation{MakeTraitID("op.ns", "target"), SyntheticTraitOverlay{std::nullopt, std::nullopt}});
    TEST_ERROR(catalog.Add(invalidOperation), ErrorCategory::Validation, "content.invalid_operation");

    ContentPackage emptyOptionOverlay = MakePackage("op_option_pack", "1.0.0", "alice", "op_option.ns");
    emptyOptionOverlay.operations.push_back(ContentOperation{
      MakeOptionID("op_option.ns", "target"), SyntheticOptionOverlay{std::nullopt, std::nullopt, std::nullopt, false}});
    TEST_ERROR(catalog.Add(emptyOptionOverlay), ErrorCategory::Validation, "content.invalid_operation");

    ContentPackage contradictoryOverlay = MakePackage("op_overlay_pack", "1.0.0", "alice", "op_overlay.ns");
    contradictoryOverlay.operations.push_back(ContentOperation{
      MakeOptionID("op_overlay.ns", "target"),
      SyntheticOptionOverlay{std::nullopt, std::nullopt, MakeTraitReference("op_overlay.ns", "trait"), true}});
    TEST_ERROR(catalog.Add(contradictoryOverlay), ErrorCategory::Validation, "content.invalid_operation");

    ContentPackage invalidTarget = MakePackage("invalid_target", "1.0.0", "alice", "invalid_target.ns");
    invalidTarget.operations.push_back(ContentOperation{ContentID{}, DisableOperation{}});
    TEST_ERROR(catalog.Add(invalidTarget), ErrorCategory::Validation, "content.invalid_identity");

    ContentPackage duplicateOperation = MakePackage("dup_op_pack", "1.0.0", "alice", "dup_op.ns");
    duplicateOperation.operations.push_back(ContentOperation{MakeTraitID("dup_op.ns", "target"), DisableOperation{}});
    duplicateOperation.operations.push_back(ContentOperation{MakeTraitID("dup_op.ns", "target"), RemoveOperation{}});
    TEST_ERROR(catalog.Add(duplicateOperation), ErrorCategory::Validation, "content.duplicate_operation");

    ContentPackage duplicateDependency = MakePackage("dup_dep_pack", "1.0.0", "alice", "dup_dep.ns");
    duplicateDependency.dependencies.push_back(PackageDependency{MakePackageID("dep_a"), MakeConstraint("any"), false});
    duplicateDependency.dependencies.push_back(
      PackageDependency{MakePackageID("dep_a"), MakeConstraint(">=1.0.0"), true});
    TEST_ERROR(catalog.Add(duplicateDependency), ErrorCategory::Validation, "content.duplicate_dependency");

    ContentPackage duplicateNamespace = MakePackage("dup_ns_pack", "1.0.0", "alice", "dup_ns.ns");
    duplicateNamespace.ownedNamespaces.push_back(TestM3Support::MakeNamespace("dup_ns.ns"));
    TEST_ERROR(catalog.Add(duplicateNamespace), ErrorCategory::Validation, "content.duplicate_namespace");

    ContentPackage badOrigin = MakePackage("origin_pack", "1.0.0", "alice", "origin.ns");
    badOrigin.sourceOrigin = CT::Content::SourceOrigin{"converted", "../unsafe"};
    TEST_ERROR_MESSAGE(catalog.Add(badOrigin), ErrorCategory::Validation, "content.invalid_origin", "origin_pack");
  }
  return true;
}

} // namespace

int main()
{
  if (!TestValidResolutionAndCanonicalTrace())
    return 1;
  if (!TestReferenceDiagnostics())
    return 2;
  if (!TestDependenciesCyclesAndDeterministicOrder())
    return 3;
  if (!TestPackageDuplicateNameAndProfileErrors())
    return 4;
  if (!TestLimitsAndStructuralValidation())
    return 5;
  return 0;
}
