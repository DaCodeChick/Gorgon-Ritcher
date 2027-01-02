#include <ct/content/composition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/core/status.hpp>
#include <ct/core/text.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using CT::Content::ContentDefinition;
using CT::Content::ContentFamily;
using CT::Content::ContentID;
using CT::Content::ContentNamespace;
using CT::Content::ContentPackage;
using CT::Content::ContentProfile;
using CT::Content::ContentReference;
using CT::Content::ContributorID;
using CT::Content::PackageCatalog;
using CT::Content::PackageDependency;
using CT::Content::PackageID;
using CT::Content::PackageVersion;
using CT::Content::ResolvedContent;
using CT::Content::SyntheticOptionDefinition;
using CT::Content::SyntheticTraitDefinition;

ContentID IDOf(std::string_view text)
{
  ContentID value;
  const CT::Core::Status status = ContentID::Parse(text, value);
  if (!status)
    throw std::runtime_error("demo identity rejected: " + std::string(text));
  return value;
}

PackageID PackageIDOf(std::string_view text)
{
  PackageID value;
  const CT::Core::Status status = CT::Content::ParsePackageID(text, value);
  if (!status)
    throw std::runtime_error("demo package id rejected: " + std::string(text));
  return value;
}

ContributorID ContributorOf(std::string_view text)
{
  ContributorID value;
  const CT::Core::Status status = CT::Content::ParseContributorID(text, value);
  if (!status)
    throw std::runtime_error("demo contributor rejected: " + std::string(text));
  return value;
}

ContentNamespace NamespaceOf(std::string_view text)
{
  ContentNamespace value;
  const CT::Core::Status status = CT::Content::ParseContentNamespace(text, value);
  if (!status)
    throw std::runtime_error("demo namespace rejected: " + std::string(text));
  return value;
}

PackageVersion VersionOf(std::string_view text)
{
  PackageVersion value;
  const CT::Core::Status status = PackageVersion::Parse(text, value);
  if (!status)
    throw std::runtime_error("demo version rejected: " + std::string(text));
  return value;
}

ContentFamily FamilyOf(std::string_view text)
{
  ContentFamily value;
  const CT::Core::Status status = CT::Content::ParseContentFamily(text, value);
  if (!status)
    throw std::runtime_error("demo family rejected: " + std::string(text));
  return value;
}

ContentReference TraitReference(std::string_view targetText)
{
  return ContentReference{FamilyOf("synthetic.trait"), IDOf(targetText)};
}

SyntheticTraitDefinition Trait(std::string_view idText, std::string label, std::int64_t magnitude)
{
  return SyntheticTraitDefinition{IDOf(idText), std::move(label), magnitude};
}

SyntheticOptionDefinition Option(std::string_view idText, std::string label, std::int64_t value,
                                 std::optional<ContentReference> traitReferenceValue)
{
  return SyntheticOptionDefinition{IDOf(idText), std::move(label), value, std::move(traitReferenceValue)};
}

ContentPackage MakePackage(std::string_view packageID, std::string_view version, std::string_view contributor,
                           std::string_view nameSpace)
{
  ContentPackage package;
  package.id = PackageIDOf(packageID);
  package.version = VersionOf(version);
  package.contributor = ContributorOf(contributor);
  package.ownedNamespaces.push_back(NamespaceOf(nameSpace));
  return package;
}

void RequireOk(const CT::Core::Status& status, std::string_view context)
{
  if (status)
    return;
  const auto diagnostic = status.Diagnostics().empty()
                            ? CT::Core::Diagnostic{CT::Core::ErrorCategory::InternalDefect, "demo.internal", "unknown"}
                            : status.Diagnostics().front();
  throw std::runtime_error(std::string(context) + ": " + diagnostic.code + ": " + diagnostic.message);
}

ContentProfile ProfileWith(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(PackageIDOf(root));
  return profile;
}

bool BuildDemoCatalog(PackageCatalog& catalog)
{
  ContentPackage core = MakePackage("core_campaign", "1.0.0", "core_team", "starlight.core");
  core.definitions.push_back(ContentDefinition{Trait("starlight.core:synthetic.trait/ember", "Ember", 10)});
  core.definitions.push_back(ContentDefinition{Trait("starlight.core:synthetic.trait/aegis", "Aegis", 4)});
  core.definitions.push_back(ContentDefinition{Option("starlight.core:synthetic.option/strike", "Strike", 6,
                                                      TraitReference("starlight.core:synthetic.trait/ember"))});

  ContentPackage expansion = MakePackage("expansion_pack", "1.2.0", "mod_team", "starlight.expansion");
  expansion.dependencies.push_back(PackageDependency{
    PackageIDOf("core_campaign"),
    CT::Content::VersionConstraint{CT::Content::VersionOperator::GreaterEqual, VersionOf("1.0.0")}, false});
  expansion.definitions.push_back(ContentDefinition{Option("starlight.expansion:synthetic.option/burst", "Burst", 9,
                                                           TraitReference("starlight.core:synthetic.trait/ember"))});
  expansion.definitions.push_back(
    ContentDefinition{Trait("starlight.expansion:synthetic.trait/resonance", "Resonance", 3)});
  expansion.operations.push_back(CT::Content::ContentOperation{
    IDOf("starlight.core:synthetic.trait/ember"), CT::Content::SyntheticTraitOverlay{"Ember II", std::nullopt}});
  expansion.operations.push_back(
    CT::Content::ContentOperation{IDOf("starlight.core:synthetic.option/strike"),
                                  CT::Content::SyntheticOptionReplacement{
                                    "Strike Prime", 8, TraitReference("starlight.core:synthetic.trait/aegis")}});

  ContentPackage cosmetic = MakePackage("cosmetic_pack", "1.0.0", "art_team", "starlight.cosmetic");
  cosmetic.dependencies.push_back(PackageDependency{
    PackageIDOf("expansion_pack"),
    CT::Content::VersionConstraint{CT::Content::VersionOperator::GreaterEqual, VersionOf("1.2.0")}, false});
  cosmetic.definitions.push_back(ContentDefinition{Trait("starlight.cosmetic:synthetic.trait/glimmer", "Glimmer", 1)});
  cosmetic.operations.push_back(CT::Content::ContentOperation{IDOf("starlight.core:synthetic.trait/ember"),
                                                              CT::Content::SyntheticTraitOverlay{std::nullopt, 25}});

  RequireOk(catalog.Add(std::move(core)), "add core package");
  RequireOk(catalog.Add(std::move(expansion)), "add expansion package");
  RequireOk(catalog.Add(std::move(cosmetic)), "add cosmetic package");
  return true;
}

void PrintResolved(const ResolvedContent& content)
{
  std::println("m3-content-demo: resolved");
  std::println("profile={}", content.ProfileName());
  std::println("revision={}", content.Revision());
  std::println("semantic_fingerprint={}", CT::Core::HexU64(content.SemanticFingerprint()));
  std::println("provenance_fingerprint={}", CT::Core::HexU64(content.ProvenanceFingerprint()));

  for (const auto& package : content.Packages())
  {
    std::print("package id={} version={} contributor={} namespaces=", package.id.Value(), package.version.Canonical(),
               package.contributor.Value());
    for (std::size_t index = 0; index < package.ownedNamespaces.size(); ++index)
    {
      if (index != 0u)
        std::print(",");
      std::print("{}", package.ownedNamespaces[index].Value());
    }
    std::println("");
  }

  for (const auto& record : content.Definitions())
  {
    std::print("definition id={} family={}", CT::Content::DefinitionID(record.definition).Canonical(),
               CT::Content::DefinitionFamilyName(record.definition));
    if (const auto* traitValue = std::get_if<SyntheticTraitDefinition>(&record.definition))
      std::print(" label={} magnitude={}", traitValue->label, traitValue->magnitude);
    else
    {
      const auto& optionValue = std::get<SyntheticOptionDefinition>(record.definition);
      std::print(" label={} value={} trait=", optionValue.label, optionValue.value);
      if (optionValue.trait.has_value())
        std::print("{}", optionValue.trait->target.Canonical());
      else
        std::print("none");
    }
    std::println("");
  }

  for (const auto& record : content.ProvenanceRecords())
  {
    std::print("provenance id={} status={} history=", record.id.Canonical(), CT::Content::ToString(record.status));
    for (std::size_t index = 0; index < record.history.size(); ++index)
    {
      if (index != 0u)
        std::print(";");
      const auto& entry = record.history[index];
      std::print("{}:{}:{}:{}@{}", index, CT::Content::ToString(entry.operation), entry.contributor.Value(),
                 entry.package.Value(), entry.version.Canonical());
    }
    std::println("");
  }
}

bool ShowRefusals(PackageCatalog& catalog, std::shared_ptr<const ResolvedContent>& published)
{
  const ContentID emberID = IDOf("starlight.core:synthetic.trait/ember");

  {
    ContentID invalid;
    const CT::Core::Status status = ContentID::Parse("Bad Namespace:synthetic.trait/ember", invalid);
    if (status || status.Diagnostics().empty() || status.Diagnostics().front().code != "content.invalid_namespace")
      return false;
    std::println("refused_identity={}", status.Diagnostics().front().code);
  }

  ContentPackage rogue = MakePackage("rogue_patch", "1.0.0", "rogue_author", "starlight.rogue");
  rogue.dependencies.push_back(PackageDependency{
    PackageIDOf("core_campaign"),
    CT::Content::VersionConstraint{CT::Content::VersionOperator::GreaterEqual, VersionOf("1.0.0")}, false});
  rogue.operations.push_back(
    CT::Content::ContentOperation{emberID, CT::Content::SyntheticTraitOverlay{"Rogue Ember", std::nullopt}});
  RequireOk(catalog.Add(std::move(rogue)), "add rogue package");

  std::shared_ptr<const ResolvedContent> result = published;
  const ResolvedContent* pointerBefore = result.get();
  const std::string revisionBefore = result->Revision();
  const CT::Core::Status conflict =
    CT::Content::ResolveContent(catalog, ProfileWith("conflict_profile", {"expansion_pack", "rogue_patch"}), result);
  if (conflict || conflict.Diagnostics().empty() ||
      conflict.Diagnostics().front().code != "content.composition_conflict")
    return false;
  if (result.get() != pointerBefore || result->Revision() != revisionBefore)
    return false;
  std::println("refused_conflict={}", conflict.Diagnostics().front().code);
  std::println("preserved_revision={}", result->Revision());

  ContentPackage broken = MakePackage("broken_reference", "1.0.0", "reference_author", "starlight.bad");
  broken.definitions.push_back(ContentDefinition{Option("starlight.bad:synthetic.option/broken", "Broken", 1,
                                                        TraitReference("starlight.bad:synthetic.trait/missing"))});
  RequireOk(catalog.Add(std::move(broken)), "add broken reference package");

  std::shared_ptr<const ResolvedContent> brokenResult;
  const CT::Core::Status referenceStatus =
    CT::Content::ResolveContent(catalog, ProfileWith("broken_profile", {"broken_reference"}), brokenResult);
  if (referenceStatus || referenceStatus.Diagnostics().empty() ||
      referenceStatus.Diagnostics().front().code != "content.reference_unresolved" || brokenResult != nullptr)
    return false;
  std::println("refused_reference={}", referenceStatus.Diagnostics().front().code);
  published = std::move(result);
  return true;
}

} // namespace

int main()
{
  try
  {
    PackageCatalog catalog;
    if (!BuildDemoCatalog(catalog))
      return 1;
    std::shared_ptr<const ResolvedContent> content;
    RequireOk(CT::Content::ResolveContent(catalog, ProfileWith("demo_profile", {"cosmetic_pack"}), content),
              "resolve demo profile");
    if (content == nullptr || content->Packages().size() != 3u || content->DefinitionCount() != 6u)
    {
      std::println(stderr, "m3-content-demo: unexpected resolved shape");
      return 1;
    }
    const auto* ember = content->FindTrait(IDOf("starlight.core:synthetic.trait/ember"));
    const auto* strike = content->FindOption(IDOf("starlight.core:synthetic.option/strike"));
    if (ember == nullptr || ember->label != "Ember II" || ember->magnitude != 25 || strike == nullptr ||
        strike->label != "Strike Prime" || strike->value != 8 || !strike->trait.has_value() ||
        strike->trait->target != IDOf("starlight.core:synthetic.trait/aegis"))
    {
      std::println(stderr, "m3-content-demo: unexpected composed values");
      return 1;
    }
    const auto* emberProvenance = content->Provenance(IDOf("starlight.core:synthetic.trait/ember"));
    if (emberProvenance == nullptr || emberProvenance->history.size() != 3u ||
        emberProvenance->history[0].contributor != ContributorOf("core_team") ||
        emberProvenance->history[1].contributor != ContributorOf("mod_team") ||
        emberProvenance->history[2].contributor != ContributorOf("art_team"))
    {
      std::println(stderr, "m3-content-demo: unexpected contributor history");
      return 1;
    }

    PrintResolved(*content);
    if (!ShowRefusals(catalog, content))
    {
      std::println(stderr, "m3-content-demo: refusal demonstration failed");
      return 1;
    }
    std::println("m3-content-demo: complete");
    return 0;
  }
  catch (const std::exception& error)
  {
    std::println(stderr, "m3-content-demo: {}", error.what());
    return 1;
  }
}
