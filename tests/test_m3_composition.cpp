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

using CT::Content::CompositionHistoryOperation;
using CT::Content::ContentDefinition;
using CT::Content::ContentID;
using CT::Content::ContentOperation;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::ContentReference;
using CT::Content::DefinitionStatus;
using CT::Content::DisableOperation;
using CT::Content::PackageCatalog;
using CT::Content::PackageDependency;
using CT::Content::RemoveOperation;
using CT::Content::ResolvedContent;
using CT::Content::SourceOrigin;
using CT::Content::SyntheticOptionDefinition;
using CT::Content::SyntheticOptionOverlay;
using CT::Content::SyntheticOptionReplacement;
using CT::Content::SyntheticTraitDefinition;
using CT::Content::SyntheticTraitOverlay;
using CT::Content::SyntheticTraitReplacement;
using CT::Core::ErrorCategory;
using TestM3Support::MakeConstraint;
using TestM3Support::MakeContributor;
using TestM3Support::MakeOption;
using TestM3Support::MakeOptionID;
using TestM3Support::MakePackage;
using TestM3Support::MakePackageID;
using TestM3Support::MakeTrait;
using TestM3Support::MakeTraitID;
using TestM3Support::MakeTraitReference;

ContentProfile ProfileWith(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(MakePackageID(root));
  return profile;
}

bool TestExplicitAddReplaceOverlayDisableRemove()
{
  ContentPackage core = MakePackage("core_pack", "1.0.0", "alice", "demo.core");
  core.definitions = {
    ContentDefinition{MakeTrait("demo.core", "ember", "Ember", 10)},
    ContentDefinition{MakeOption("demo.core", "strike", "Strike", 5, MakeTraitReference("demo.core", "ember"))},
    ContentDefinition{MakeTrait("demo.core", "guard", "Guard", 4)}};

  ContentPackage mods = MakePackage("mods_pack", "1.1.0", "bob", "demo.mods");
  mods.dependencies.push_back(PackageDependency{MakePackageID("core_pack"), MakeConstraint(">=1.0.0"), false});
  mods.definitions = {ContentDefinition{MakeTrait("demo.mods", "added", "Added", 2)}};
  mods.operations = {
    ContentOperation{MakeTraitID("demo.core", "ember"), SyntheticTraitOverlay{"Ember Overlay", std::nullopt}},
    ContentOperation{MakeOptionID("demo.core", "strike"),
                     SyntheticOptionReplacement{"Strike Replaced", 9, MakeTraitReference("demo.core", "guard")}}};

  ContentPackage polish = MakePackage("polish_pack", "1.0.0", "bob", "demo.polish");
  polish.dependencies.push_back(PackageDependency{MakePackageID("mods_pack"), MakeConstraint(">=1.1.0"), false});
  polish.operations = {
    ContentOperation{MakeTraitID("demo.core", "ember"), SyntheticTraitOverlay{std::nullopt, 99}},
    ContentOperation{MakeOptionID("demo.core", "strike"),
                     SyntheticOptionOverlay{std::nullopt, std::nullopt, std::nullopt, true}},
    ContentOperation{MakeTraitID("demo.mods", "added"), SyntheticTraitReplacement{"Added Replaced", 3}}};

  PackageCatalog catalog;
  TEST_OK(catalog.Add(core));
  TEST_OK(catalog.Add(mods));
  TEST_OK(catalog.Add(polish));
  std::shared_ptr<const ResolvedContent> content;
  TEST_OK(CT::Content::ResolveContent(catalog, ProfileWith("composition_demo", {"polish_pack"}), content));
  TEST_CHECK(content != nullptr);
  TEST_CHECK(content->Packages().size() == 3u);
  TEST_CHECK(content->Packages()[0].id == MakePackageID("core_pack"));
  TEST_CHECK(content->Packages()[1].id == MakePackageID("mods_pack"));
  TEST_CHECK(content->Packages()[2].id == MakePackageID("polish_pack"));
  TEST_CHECK(content->DefinitionCount() == 4u);

  const ContentID strikeID = MakeOptionID("demo.core", "strike");
  const ContentID emberID = MakeTraitID("demo.core", "ember");
  const ContentID guardID = MakeTraitID("demo.core", "guard");
  const ContentID addedID = MakeTraitID("demo.mods", "added");
  const std::vector<ContentID> expectedOrder{strikeID, emberID, guardID, addedID};
  for (std::size_t index = 0; index < expectedOrder.size(); ++index)
    TEST_CHECK(CT::Content::DefinitionID(content->Definitions()[index].definition) == expectedOrder[index]);

  const SyntheticTraitDefinition* ember = content->FindTrait(emberID);
  TEST_CHECK(ember != nullptr);
  TEST_CHECK(ember->label == "Ember Overlay");
  TEST_CHECK(ember->magnitude == 99);
  const SyntheticOptionDefinition* strike = content->FindOption(strikeID);
  TEST_CHECK(strike != nullptr);
  TEST_CHECK(strike->label == "Strike Replaced");
  TEST_CHECK(strike->value == 9);
  TEST_CHECK(!strike->trait.has_value());
  const SyntheticTraitDefinition* guard = content->FindTrait(guardID);
  TEST_CHECK(guard != nullptr);
  TEST_CHECK(guard->label == "Guard");
  TEST_CHECK(guard->magnitude == 4);
  const SyntheticTraitDefinition* added = content->FindTrait(addedID);
  TEST_CHECK(added != nullptr);
  TEST_CHECK(added->label == "Added Replaced");
  TEST_CHECK(added->magnitude == 3);

  const auto* emberProvenance = content->Provenance(emberID);
  TEST_CHECK(emberProvenance != nullptr);
  TEST_CHECK(emberProvenance->history.size() == 3u);
  TEST_CHECK(emberProvenance->history[0].operation == CompositionHistoryOperation::Add);
  TEST_CHECK(emberProvenance->history[0].contributor == MakeContributor("alice"));
  TEST_CHECK(emberProvenance->history[0].package == MakePackageID("core_pack"));
  TEST_CHECK(emberProvenance->history[0].version == TestM3Support::MakeVersion("1.0.0"));
  TEST_CHECK(emberProvenance->history[1].operation == CompositionHistoryOperation::Overlay);
  TEST_CHECK(emberProvenance->history[1].contributor == MakeContributor("bob"));
  TEST_CHECK(emberProvenance->history[1].package == MakePackageID("mods_pack"));
  TEST_CHECK(emberProvenance->history[1].version == TestM3Support::MakeVersion("1.1.0"));
  TEST_CHECK(emberProvenance->history[2].operation == CompositionHistoryOperation::Overlay);
  TEST_CHECK(emberProvenance->history[2].contributor == MakeContributor("bob"));
  TEST_CHECK(emberProvenance->history[2].package == MakePackageID("polish_pack"));

  const auto* strikeProvenance = content->Provenance(strikeID);
  TEST_CHECK(strikeProvenance != nullptr);
  TEST_CHECK(strikeProvenance->history.size() == 3u);
  TEST_CHECK(strikeProvenance->history[1].operation == CompositionHistoryOperation::Replace);
  TEST_CHECK(strikeProvenance->history[1].package == MakePackageID("mods_pack"));
  TEST_CHECK(strikeProvenance->history[2].operation == CompositionHistoryOperation::Overlay);
  TEST_CHECK(strikeProvenance->history[2].package == MakePackageID("polish_pack"));

  const auto* addedProvenance = content->Provenance(addedID);
  TEST_CHECK(addedProvenance != nullptr);
  TEST_CHECK(addedProvenance->history.size() == 2u);
  TEST_CHECK(addedProvenance->history[0].operation == CompositionHistoryOperation::Add);
  TEST_CHECK(addedProvenance->history[0].contributor == MakeContributor("bob"));
  TEST_CHECK(addedProvenance->history[1].operation == CompositionHistoryOperation::Replace);
  TEST_CHECK(addedProvenance->history[1].contributor == MakeContributor("bob"));

  // Disable/remove produce inactive provenance records and remove resolved definitions.
  ContentPackage disablePack = MakePackage("disable_pack", "1.0.0", "carol", "demo.disable");
  disablePack.dependencies.push_back(PackageDependency{MakePackageID("core_pack"), MakeConstraint(">=1.0.0"), false});
  disablePack.operations = {ContentOperation{MakeTraitID("demo.core", "guard"), RemoveOperation{}},
                            ContentOperation{MakeOptionID("demo.core", "strike"), DisableOperation{}}};
  PackageCatalog inactiveCatalog;
  TEST_OK(inactiveCatalog.Add(core));
  TEST_OK(inactiveCatalog.Add(disablePack));
  std::shared_ptr<const ResolvedContent> inactive;
  TEST_OK(CT::Content::ResolveContent(inactiveCatalog, ProfileWith("inactive_profile", {"disable_pack"}), inactive));
  TEST_CHECK(inactive != nullptr);
  TEST_CHECK(inactive->DefinitionCount() == 1u);
  TEST_CHECK(inactive->Find(guardID) == nullptr);
  TEST_CHECK(inactive->Find(strikeID) == nullptr);
  TEST_CHECK(inactive->FindTrait(emberID) != nullptr);
  TEST_CHECK(inactive->ProvenanceRecords().size() == 3u);
  const auto* guardRecord = inactive->Provenance(guardID);
  TEST_CHECK(guardRecord != nullptr);
  TEST_CHECK(guardRecord->status == DefinitionStatus::Removed);
  TEST_CHECK(guardRecord->history.size() == 2u);
  TEST_CHECK(guardRecord->history[1].operation == CompositionHistoryOperation::Remove);
  const auto* strikeRecord = inactive->Provenance(strikeID);
  TEST_CHECK(strikeRecord != nullptr);
  TEST_CHECK(strikeRecord->status == DefinitionStatus::Disabled);
  TEST_CHECK(strikeRecord->history[1].operation == CompositionHistoryOperation::Disable);
  TEST_CHECK(inactive->ProvenanceText().find("status=removed") != std::string::npos);
  TEST_CHECK(inactive->ProvenanceText().find("status=disabled") != std::string::npos);
  TEST_CHECK(inactive->SemanticText().find("demo.core:synthetic.option/strike") == std::string::npos);
  return true;
}

bool TestOrderedModifiersAndConflictDetection()
{
  ContentPackage core = MakePackage("conflict_core", "1.0.0", "alice", "conflict.base");
  const ContentID targetID = MakeTraitID("conflict.base", "target");
  core.definitions = {ContentDefinition{MakeTrait("conflict.base", "target", "Base", 1)}};

  ContentPackage modA = MakePackage("conflict_a", "1.0.0", "charlie", "conflict.a");
  modA.dependencies.push_back(PackageDependency{MakePackageID("conflict_core"), MakeConstraint(">=1.0.0"), false});
  modA.operations = {ContentOperation{targetID, SyntheticTraitOverlay{"From A", std::nullopt}}};

  ContentPackage modB = MakePackage("conflict_b", "1.0.0", "dana", "conflict.b");
  modB.dependencies.push_back(PackageDependency{MakePackageID("conflict_core"), MakeConstraint(">=1.0.0"), false});
  modB.operations = {ContentOperation{targetID, SyntheticTraitReplacement{"From B", 9}}};

  PackageCatalog conflictCatalog;
  TEST_OK(conflictCatalog.Add(core));
  TEST_OK(conflictCatalog.Add(modA));
  TEST_OK(conflictCatalog.Add(modB));

  std::shared_ptr<const ResolvedContent> existing;
  TEST_OK(CT::Content::ResolveContent(conflictCatalog, ProfileWith("core_profile", {"conflict_core"}), existing));
  const std::shared_ptr<const ResolvedContent> existingPointer = existing;
  const std::string existingRevision = existing->Revision();
  const std::string existingTrace = existing->ProvenanceText();

  const auto conflictStatus = CT::Content::ResolveContent(
    conflictCatalog, ProfileWith("conflict_profile", {"conflict_a", "conflict_b"}), existing);
  TEST_ERROR_MESSAGE(conflictStatus, ErrorCategory::Validation, "content.composition_conflict",
                     "conflict.base:synthetic.trait/target");
  const std::string& conflictMessage = conflictStatus.Diagnostics().front().message;
  TEST_CHECK(conflictMessage.find("conflict_a") != std::string::npos);
  TEST_CHECK(conflictMessage.find("conflict_b") != std::string::npos);
  TEST_CHECK(conflictMessage.find("charlie") != std::string::npos);
  TEST_CHECK(conflictMessage.find("dana") != std::string::npos);
  TEST_CHECK(conflictMessage.find("overlay") != std::string::npos);
  TEST_CHECK(conflictMessage.find("replace") != std::string::npos);
  TEST_CHECK(existing == existingPointer);
  TEST_CHECK(existing->Revision() == existingRevision);
  TEST_CHECK(existing->ProvenanceText() == existingTrace);

  const auto conflictAgain = CT::Content::ResolveContent(
    conflictCatalog, ProfileWith("conflict_profile", {"conflict_b", "conflict_a"}), existing);
  TEST_ERROR(conflictAgain, ErrorCategory::Validation, "content.composition_conflict");
  TEST_CHECK(conflictAgain.Diagnostics().front().message == conflictMessage);
  TEST_CHECK(existing == existingPointer);

  // A dependency chain gives explicit ordering and is accepted with full attribution.
  ContentPackage orderedA = MakePackage("ordered_a", "1.0.0", "charlie", "ordered.a");
  orderedA.dependencies.push_back(PackageDependency{MakePackageID("conflict_core"), MakeConstraint(">=1.0.0"), false});
  orderedA.operations = {ContentOperation{targetID, SyntheticTraitOverlay{"First", std::nullopt}}};
  ContentPackage orderedB = MakePackage("ordered_b", "1.0.0", "dana", "ordered.b");
  orderedB.dependencies.push_back(PackageDependency{MakePackageID("ordered_a"), MakeConstraint(">=1.0.0"), false});
  orderedB.operations = {ContentOperation{targetID, SyntheticTraitOverlay{std::nullopt, 42}}};
  ContentPackage orderedC = MakePackage("ordered_c", "1.0.0", "erin", "ordered.c");
  orderedC.dependencies.push_back(PackageDependency{MakePackageID("ordered_b"), MakeConstraint(">=1.0.0"), false});
  orderedC.operations = {ContentOperation{targetID, SyntheticTraitOverlay{"Third", std::nullopt}}};
  PackageCatalog orderedCatalog;
  TEST_OK(orderedCatalog.Add(core));
  TEST_OK(orderedCatalog.Add(orderedA));
  TEST_OK(orderedCatalog.Add(orderedB));
  TEST_OK(orderedCatalog.Add(orderedC));
  std::shared_ptr<const ResolvedContent> ordered;
  TEST_OK(CT::Content::ResolveContent(orderedCatalog, ProfileWith("ordered_profile", {"ordered_c"}), ordered));
  TEST_CHECK(ordered != nullptr);
  TEST_CHECK(ordered->Packages().size() == 4u);
  TEST_CHECK(ordered->Packages()[0].id == MakePackageID("conflict_core"));
  TEST_CHECK(ordered->Packages()[1].id == MakePackageID("ordered_a"));
  TEST_CHECK(ordered->Packages()[2].id == MakePackageID("ordered_b"));
  TEST_CHECK(ordered->Packages()[3].id == MakePackageID("ordered_c"));
  const SyntheticTraitDefinition* resolvedTarget = ordered->FindTrait(targetID);
  TEST_CHECK(resolvedTarget != nullptr);
  TEST_CHECK(resolvedTarget->label == "Third");
  TEST_CHECK(resolvedTarget->magnitude == 42);
  const auto* orderedProvenance = ordered->Provenance(targetID);
  TEST_CHECK(orderedProvenance != nullptr);
  TEST_CHECK(orderedProvenance->history.size() == 4u);
  TEST_CHECK(orderedProvenance->history[0].contributor == MakeContributor("alice"));
  TEST_CHECK(orderedProvenance->history[1].contributor == MakeContributor("charlie"));
  TEST_CHECK(orderedProvenance->history[2].contributor == MakeContributor("dana"));
  TEST_CHECK(orderedProvenance->history[3].contributor == MakeContributor("erin"));
  TEST_CHECK(orderedProvenance->history[1].operation == CompositionHistoryOperation::Overlay);
  TEST_CHECK(orderedProvenance->history[3].package == MakePackageID("ordered_c"));
  return true;
}

bool TestInvalidCompositionRefusals()
{
  ContentPackage core = MakePackage("invalid_core", "1.0.0", "alice", "invalid.core");
  const ContentID traitID = MakeTraitID("invalid.core", "trait");
  const ContentID optionID = MakeOptionID("invalid.core", "option");
  const ContentID otherTraitID = MakeTraitID("invalid.core", "other");
  core.definitions = {
    ContentDefinition{MakeTrait("invalid.core", "trait", "Trait", 1)},
    ContentDefinition{MakeTrait("invalid.core", "other", "Other", 2)},
    ContentDefinition{MakeOption("invalid.core", "option", "Option", 3, MakeTraitReference("invalid.core", "trait"))}};

  PackageCatalog baseCatalog;
  TEST_OK(baseCatalog.Add(core));
  std::shared_ptr<const ResolvedContent> validContent;
  TEST_OK(CT::Content::ResolveContent(baseCatalog, ProfileWith("valid", {"invalid_core"}), validContent));
  const std::shared_ptr<const ResolvedContent> preserved = validContent;

  // Replacement or overlay family must match the target definition family.
  ContentPackage wrongReplacement = MakePackage("wrong_replace", "1.0.0", "bob", "invalid.replace");
  wrongReplacement.dependencies.push_back(
    PackageDependency{MakePackageID("invalid_core"), MakeConstraint(">=1.0.0"), false});
  wrongReplacement.operations = {
    ContentOperation{traitID, SyntheticOptionReplacement{"Wrong family", 1, std::nullopt}}};
  PackageCatalog wrongReplaceCatalog;
  TEST_OK(wrongReplaceCatalog.Add(core));
  TEST_OK(wrongReplaceCatalog.Add(wrongReplacement));
  const auto wrongReplaceStatus = CT::Content::ResolveContent(
    wrongReplaceCatalog, ProfileWith("wrong_replace_profile", {"wrong_replace"}), validContent);
  TEST_ERROR_MESSAGE(wrongReplaceStatus, ErrorCategory::Validation, "content.operation_family_mismatch",
                     "invalid.core:synthetic.trait/trait");
  TEST_CHECK(wrongReplaceStatus.Diagnostics().front().message.find("wrong_replace") != std::string::npos);
  TEST_CHECK(validContent == preserved);

  ContentPackage wrongOverlay = MakePackage("wrong_overlay", "1.0.0", "bob", "invalid.overlay");
  wrongOverlay.dependencies.push_back(
    PackageDependency{MakePackageID("invalid_core"), MakeConstraint(">=1.0.0"), false});
  wrongOverlay.operations = {
    ContentOperation{traitID, SyntheticOptionOverlay{"Wrong family", std::nullopt, std::nullopt, false}}};
  PackageCatalog wrongOverlayCatalog;
  TEST_OK(wrongOverlayCatalog.Add(core));
  TEST_OK(wrongOverlayCatalog.Add(wrongOverlay));
  TEST_ERROR(CT::Content::ResolveContent(wrongOverlayCatalog, ProfileWith("wrong_overlay_profile", {"wrong_overlay"}),
                                         validContent),
             ErrorCategory::Validation, "content.operation_family_mismatch");
  TEST_CHECK(validContent == preserved);

  // A package cannot modify its own implicit addition.
  ContentPackage selfPackage = MakePackage("self_package", "1.0.0", "bob", "invalid.self");
  selfPackage.definitions = {ContentDefinition{MakeTrait("invalid.self", "own", "Own", 1)}};
  selfPackage.operations = {
    ContentOperation{MakeTraitID("invalid.self", "own"), SyntheticTraitOverlay{"Changed", std::nullopt}}};
  PackageCatalog selfCatalog;
  TEST_OK(selfCatalog.Add(selfPackage));
  const auto selfStatus =
    CT::Content::ResolveContent(selfCatalog, ProfileWith("self_profile", {"self_package"}), validContent);
  TEST_ERROR_MESSAGE(selfStatus, ErrorCategory::Validation, "content.composition_conflict",
                     "invalid.self:synthetic.trait/own");
  TEST_CHECK(selfStatus.Diagnostics().front().message.find("self_package") != std::string::npos);
  TEST_CHECK(validContent == preserved);

  // Operation target must exist and be visible through declared dependencies.
  ContentPackage missingTarget = MakePackage("missing_target", "1.0.0", "bob", "invalid.missing_op");
  missingTarget.operations = {
    ContentOperation{MakeTraitID("invalid.absent", "ghost"), SyntheticTraitOverlay{"Ghost", std::nullopt}}};
  PackageCatalog missingCatalog;
  TEST_OK(missingCatalog.Add(missingTarget));
  TEST_ERROR_MESSAGE(
    CT::Content::ResolveContent(missingCatalog, ProfileWith("missing_profile", {"missing_target"}), validContent),
    ErrorCategory::Validation, "content.operation_target_missing", "invalid.absent:synthetic.trait/ghost");

  ContentPackage hiddenModifier = MakePackage("hidden_modifier", "1.0.0", "bob", "invalid.hidden");
  hiddenModifier.operations = {ContentOperation{traitID, SyntheticTraitOverlay{"Hidden", std::nullopt}}};
  PackageCatalog hiddenCatalog;
  TEST_OK(hiddenCatalog.Add(core));
  TEST_OK(hiddenCatalog.Add(hiddenModifier));
  const auto hiddenStatus = CT::Content::ResolveContent(
    hiddenCatalog, ProfileWith("hidden_profile", {"invalid_core", "hidden_modifier"}), validContent);
  TEST_ERROR_MESSAGE(hiddenStatus, ErrorCategory::Validation, "content.operation_not_visible",
                     "invalid.core:synthetic.trait/trait");
  TEST_CHECK(hiddenStatus.Diagnostics().front().message.find("invalid_core") != std::string::npos);
  TEST_CHECK(validContent == preserved);

  // A dependency-ordered operation cannot target an identity already disabled or removed.
  ContentPackage disabler = MakePackage("disabler_pack", "1.0.0", "bob", "invalid.disabler");
  disabler.dependencies.push_back(PackageDependency{MakePackageID("invalid_core"), MakeConstraint(">=1.0.0"), false});
  disabler.operations = {ContentOperation{otherTraitID, DisableOperation{}}};
  ContentPackage follower = MakePackage("follower_pack", "1.0.0", "carol", "invalid.follower");
  follower.dependencies.push_back(PackageDependency{MakePackageID("disabler_pack"), MakeConstraint(">=1.0.0"), false});
  follower.operations = {ContentOperation{otherTraitID, SyntheticTraitOverlay{"Late", std::nullopt}}};
  PackageCatalog disabledChain;
  TEST_OK(disabledChain.Add(core));
  TEST_OK(disabledChain.Add(disabler));
  TEST_OK(disabledChain.Add(follower));
  const auto disabledStatus =
    CT::Content::ResolveContent(disabledChain, ProfileWith("disabled_chain_profile", {"follower_pack"}), validContent);
  TEST_ERROR_MESSAGE(disabledStatus, ErrorCategory::Validation, "content.operation_target_unavailable",
                     "invalid.core:synthetic.trait/other");
  TEST_CHECK(disabledStatus.Diagnostics().front().message.find("disabled") != std::string::npos);
  TEST_CHECK(disabledStatus.Diagnostics().front().message.find("follower_pack") != std::string::npos);
  TEST_CHECK(validContent == preserved);

  ContentPackage remover = disabler;
  remover.id = MakePackageID("remover_pack");
  remover.operations = {ContentOperation{otherTraitID, RemoveOperation{}}};
  ContentPackage removeFollower = MakePackage("remove_follower", "1.0.0", "carol", "invalid.remove_follower");
  removeFollower.dependencies.push_back(
    PackageDependency{MakePackageID("remover_pack"), MakeConstraint(">=1.0.0"), false});
  removeFollower.operations = {ContentOperation{otherTraitID, SyntheticTraitOverlay{"Late", std::nullopt}}};
  PackageCatalog removedChain;
  TEST_OK(removedChain.Add(core));
  TEST_OK(removedChain.Add(remover));
  TEST_OK(removedChain.Add(removeFollower));
  const auto removedStatus =
    CT::Content::ResolveContent(removedChain, ProfileWith("removed_chain_profile", {"remove_follower"}), validContent);
  TEST_ERROR_MESSAGE(removedStatus, ErrorCategory::Validation, "content.operation_target_unavailable",
                     "invalid.core:synthetic.trait/other");
  TEST_CHECK(removedStatus.Diagnostics().front().message.find("removed") != std::string::npos);
  TEST_CHECK(validContent == preserved);

  // A reference introduced by an operation uses the modifying package's visibility.
  ContentPackage replacementReference = MakePackage("replacement_reference", "1.0.0", "bob", "invalid.replacement_ref");
  replacementReference.dependencies.push_back(
    PackageDependency{MakePackageID("invalid_core"), MakeConstraint(">=1.0.0"), false});
  replacementReference.operations = {ContentOperation{
    optionID, SyntheticOptionReplacement{"Option Replaced", 4, MakeTraitReference("invalid.core", "other")}}};
  PackageCatalog referenceCatalog;
  TEST_OK(referenceCatalog.Add(core));
  TEST_OK(referenceCatalog.Add(replacementReference));
  std::shared_ptr<const ResolvedContent> replacementResult;
  TEST_OK(CT::Content::ResolveContent(
    referenceCatalog, ProfileWith("replacement_reference_profile", {"replacement_reference"}), replacementResult));
  TEST_CHECK(replacementResult != nullptr);
  const SyntheticOptionDefinition* replacedOption = replacementResult->FindOption(optionID);
  TEST_CHECK(replacedOption != nullptr);
  TEST_CHECK(replacedOption->trait.has_value());
  TEST_CHECK(replacedOption->trait->target == otherTraitID);
  const auto* replacementProvenance = replacementResult->Provenance(optionID);
  TEST_CHECK(replacementProvenance != nullptr);
  TEST_CHECK(replacementProvenance->history.back().operation == CompositionHistoryOperation::Replace);
  TEST_CHECK(replacementProvenance->history.back().package == MakePackageID("replacement_reference"));
  return true;
}

bool TestProvenanceSeparationAndSharedContributors()
{
  auto build = [](std::string_view packageName, std::string_view contributorName, std::string_view profileName,
                  std::optional<SourceOrigin> origin)
  {
    ContentPackage package = MakePackage(packageName, "1.0.0", contributorName, "shared.ns");
    package.definitions = {ContentDefinition{MakeTrait("shared.ns", "common", "Common", 7)}};
    package.sourceOrigin = std::move(origin);
    PackageCatalog catalog;
    TestM3Support::RequireOk(catalog.Add(package), "add provenance package");
    return std::pair<PackageCatalog, ContentProfile>{std::move(catalog),
                                                     ProfileWith(std::string(profileName), {packageName})};
  };

  auto authoredInputs = build("alpha_package", "alice", "profile_a", std::nullopt);
  auto convertedInputs = build("beta_package", "bob", "profile_b", SourceOrigin{"converted", "records/common.json"});
  std::shared_ptr<const ResolvedContent> authored;
  std::shared_ptr<const ResolvedContent> converted;
  TEST_OK(CT::Content::ResolveContent(authoredInputs.first, authoredInputs.second, authored));
  TEST_OK(CT::Content::ResolveContent(convertedInputs.first, convertedInputs.second, converted));
  TEST_CHECK(authored != nullptr);
  TEST_CHECK(converted != nullptr);

  // Semantic identity and fingerprints exclude provenance, packages and profile.
  TEST_CHECK(authored->Revision() == converted->Revision());
  TEST_CHECK(authored->SemanticFingerprint() == converted->SemanticFingerprint());
  TEST_CHECK(authored->SemanticText() == converted->SemanticText());
  TEST_CHECK(authored->ProvenanceFingerprint() != converted->ProvenanceFingerprint());
  TEST_CHECK(authored->ProvenanceText() != converted->ProvenanceText());
  TEST_CHECK(authored->SemanticText().find("alice") == std::string::npos);
  TEST_CHECK(authored->SemanticText().find("bob") == std::string::npos);
  TEST_CHECK(authored->SemanticText().find("profile_a") == std::string::npos);
  TEST_CHECK(authored->SemanticText().find("records/common.json") == std::string::npos);
  TEST_CHECK(authored->ProvenanceText().find("profile=profile_a") != std::string::npos);
  TEST_CHECK(authored->ProvenanceText().find("contributor=alice") != std::string::npos);
  TEST_CHECK(authored->ProvenanceText().find("origin=none") != std::string::npos);
  TEST_CHECK(converted->ProvenanceText().find("profile=profile_b") != std::string::npos);
  TEST_CHECK(converted->ProvenanceText().find("contributor=bob") != std::string::npos);
  TEST_CHECK(converted->ProvenanceText().find("origin=converted:records/common.json") != std::string::npos);

  TEST_CHECK(!authored->Packages()[0].sourceOrigin.has_value());
  TEST_CHECK(converted->Packages()[0].sourceOrigin.has_value());
  TEST_CHECK(converted->Packages()[0].sourceOrigin->kind == "converted");
  TEST_CHECK(converted->Packages()[0].sourceOrigin->locator == "records/common.json");

  const ContentID commonID = MakeTraitID("shared.ns", "common");
  TEST_CHECK(authored->Provenance(commonID) != nullptr);
  TEST_CHECK(converted->Provenance(commonID) != nullptr);
  TEST_CHECK(authored->Provenance(commonID)->history[0].contributor == MakeContributor("alice"));
  TEST_CHECK(converted->Provenance(commonID)->history[0].contributor == MakeContributor("bob"));
  TEST_CHECK(authored->Provenance(commonID)->history[0].package == MakePackageID("alpha_package"));
  TEST_CHECK(converted->Provenance(commonID)->history[0].package == MakePackageID("beta_package"));

  // The same contributor may author multiple packages; every attribution entry is retained.
  ContentPackage base = MakePackage("shared_base", "1.0.0", "shared_author", "shared.base");
  base.definitions = {ContentDefinition{MakeTrait("shared.base", "target", "Target", 1)}};
  ContentPackage addon = MakePackage("shared_addon", "1.0.0", "shared_author", "shared.addon");
  addon.dependencies.push_back(PackageDependency{MakePackageID("shared_base"), MakeConstraint(">=1.0.0"), false});
  addon.operations = {ContentOperation{MakeTraitID("shared.base", "target"), SyntheticTraitOverlay{"Updated", 8}}};
  PackageCatalog sharedCatalog;
  TEST_OK(sharedCatalog.Add(base));
  TEST_OK(sharedCatalog.Add(addon));
  std::shared_ptr<const ResolvedContent> shared;
  TEST_OK(CT::Content::ResolveContent(sharedCatalog, ProfileWith("shared_profile", {"shared_addon"}), shared));
  TEST_CHECK(shared != nullptr);
  TEST_CHECK(shared->Packages().size() == 2u);
  TEST_CHECK(shared->Packages()[0].contributor == MakeContributor("shared_author"));
  TEST_CHECK(shared->Packages()[1].contributor == MakeContributor("shared_author"));
  const auto* sharedHistory = shared->Provenance(MakeTraitID("shared.base", "target"));
  TEST_CHECK(sharedHistory != nullptr);
  TEST_CHECK(sharedHistory->history.size() == 2u);
  TEST_CHECK(sharedHistory->history[0].contributor == MakeContributor("shared_author"));
  TEST_CHECK(sharedHistory->history[0].package == MakePackageID("shared_base"));
  TEST_CHECK(sharedHistory->history[1].contributor == MakeContributor("shared_author"));
  TEST_CHECK(sharedHistory->history[1].package == MakePackageID("shared_addon"));
  TEST_CHECK(sharedHistory->history[1].operation == CompositionHistoryOperation::Overlay);
  TEST_CHECK(shared->ProvenanceText().find("history id=shared.base:synthetic.trait/target index=0") !=
             std::string::npos);
  TEST_CHECK(shared->ProvenanceText().find("history id=shared.base:synthetic.trait/target index=1") !=
             std::string::npos);
  return true;
}

} // namespace

int main()
{
  if (!TestExplicitAddReplaceOverlayDisableRemove())
    return 1;
  if (!TestOrderedModifiersAndConflictDetection())
    return 2;
  if (!TestInvalidCompositionRefusals())
    return 3;
  if (!TestProvenanceSeparationAndSharedContributors())
    return 4;
  return 0;
}
