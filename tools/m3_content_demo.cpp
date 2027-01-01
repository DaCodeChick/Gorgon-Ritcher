#include <ct/content/composition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using ct::content::ContentFamily;
using ct::content::ContentId;
using ct::content::ContentNamespace;
using ct::content::ContentPackage;
using ct::content::ContentProfile;
using ct::content::ContentReference;
using ct::content::ContributorId;
using ct::content::PackageCatalog;
using ct::content::PackageDependency;
using ct::content::PackageId;
using ct::content::PackageVersion;
using ct::content::ResolvedContent;
using ct::content::SyntheticDefinition;
using ct::content::SyntheticOptionDefinition;
using ct::content::SyntheticTraitDefinition;

ContentId id_of(std::string_view text)
{
  ContentId value;
  const ct::core::Status status = ContentId::parse(text, value);
  if (!status)
    throw std::runtime_error("demo identity rejected: " + std::string(text));
  return value;
}

PackageId package_id_of(std::string_view text)
{
  PackageId value;
  const ct::core::Status status = ct::content::parse_package_id(text, value);
  if (!status)
    throw std::runtime_error("demo package id rejected: " + std::string(text));
  return value;
}

ContributorId contributor_of(std::string_view text)
{
  ContributorId value;
  const ct::core::Status status = ct::content::parse_contributor_id(text, value);
  if (!status)
    throw std::runtime_error("demo contributor rejected: " + std::string(text));
  return value;
}

ContentNamespace namespace_of(std::string_view text)
{
  ContentNamespace value;
  const ct::core::Status status = ct::content::parse_content_namespace(text, value);
  if (!status)
    throw std::runtime_error("demo namespace rejected: " + std::string(text));
  return value;
}

PackageVersion version_of(std::string_view text)
{
  PackageVersion value;
  const ct::core::Status status = PackageVersion::parse(text, value);
  if (!status)
    throw std::runtime_error("demo version rejected: " + std::string(text));
  return value;
}

ContentFamily family_of(std::string_view text)
{
  ContentFamily value;
  const ct::core::Status status = ct::content::parse_content_family(text, value);
  if (!status)
    throw std::runtime_error("demo family rejected: " + std::string(text));
  return value;
}

ContentReference trait_reference(std::string_view target_text)
{
  return ContentReference{family_of("synthetic.trait"), id_of(target_text)};
}

SyntheticTraitDefinition trait(std::string_view id_text, std::string label, std::int64_t magnitude)
{
  return SyntheticTraitDefinition{id_of(id_text), std::move(label), magnitude};
}

SyntheticOptionDefinition option(std::string_view id_text, std::string label, std::int64_t value,
                                 std::optional<ContentReference> trait_reference_value)
{
  return SyntheticOptionDefinition{id_of(id_text), std::move(label), value, std::move(trait_reference_value)};
}

ContentPackage make_package(std::string_view package_id, std::string_view version, std::string_view contributor,
                            std::string_view name_space)
{
  ContentPackage package;
  package.id = package_id_of(package_id);
  package.version = version_of(version);
  package.contributor = contributor_of(contributor);
  package.owned_namespaces.push_back(namespace_of(name_space));
  return package;
}

void require_ok(const ct::core::Status& status, std::string_view context)
{
  if (status)
    return;
  const auto diagnostic = status.diagnostics().empty()
                            ? ct::core::Diagnostic{ct::core::ErrorCategory::internal_defect, "demo.internal", "unknown"}
                            : status.diagnostics().front();
  throw std::runtime_error(std::string(context) + ": " + diagnostic.code + ": " + diagnostic.message);
}

std::string hex64(std::uint64_t value)
{
  std::ostringstream stream;
  stream << std::uppercase << std::hex << std::setfill('0') << std::setw(16) << value;
  return stream.str();
}

ContentProfile profile_with(std::string name, std::initializer_list<std::string_view> roots)
{
  ContentProfile profile;
  profile.name = std::move(name);
  for (const std::string_view root : roots)
    profile.packages.push_back(package_id_of(root));
  return profile;
}

bool build_demo_catalog(PackageCatalog& catalog)
{
  ContentPackage core = make_package("core_campaign", "1.0.0", "core_team", "starlight.core");
  core.definitions.push_back(SyntheticDefinition{trait("starlight.core:synthetic.trait/ember", "Ember", 10)});
  core.definitions.push_back(SyntheticDefinition{trait("starlight.core:synthetic.trait/aegis", "Aegis", 4)});
  core.definitions.push_back(SyntheticDefinition{option("starlight.core:synthetic.option/strike", "Strike", 6,
                                                        trait_reference("starlight.core:synthetic.trait/ember"))});

  ContentPackage expansion = make_package("expansion_pack", "1.2.0", "mod_team", "starlight.expansion");
  expansion.dependencies.push_back(PackageDependency{
    package_id_of("core_campaign"),
    ct::content::VersionConstraint{ct::content::VersionOperator::greater_equal, version_of("1.0.0")}, false});
  expansion.definitions.push_back(SyntheticDefinition{option("starlight.expansion:synthetic.option/burst", "Burst", 9,
                                                             trait_reference("starlight.core:synthetic.trait/ember"))});
  expansion.definitions.push_back(
    SyntheticDefinition{trait("starlight.expansion:synthetic.trait/resonance", "Resonance", 3)});
  expansion.operations.push_back(ct::content::ContentOperation{
    id_of("starlight.core:synthetic.trait/ember"), ct::content::SyntheticTraitOverlay{"Ember II", std::nullopt}});
  expansion.operations.push_back(
    ct::content::ContentOperation{id_of("starlight.core:synthetic.option/strike"),
                                  ct::content::SyntheticOptionReplacement{
                                    "Strike Prime", 8, trait_reference("starlight.core:synthetic.trait/aegis")}});

  ContentPackage cosmetic = make_package("cosmetic_pack", "1.0.0", "art_team", "starlight.cosmetic");
  cosmetic.dependencies.push_back(PackageDependency{
    package_id_of("expansion_pack"),
    ct::content::VersionConstraint{ct::content::VersionOperator::greater_equal, version_of("1.2.0")}, false});
  cosmetic.definitions.push_back(
    SyntheticDefinition{trait("starlight.cosmetic:synthetic.trait/glimmer", "Glimmer", 1)});
  cosmetic.operations.push_back(ct::content::ContentOperation{id_of("starlight.core:synthetic.trait/ember"),
                                                              ct::content::SyntheticTraitOverlay{std::nullopt, 25}});

  require_ok(catalog.add(std::move(core)), "add core package");
  require_ok(catalog.add(std::move(expansion)), "add expansion package");
  require_ok(catalog.add(std::move(cosmetic)), "add cosmetic package");
  return true;
}

void print_resolved(const ResolvedContent& content)
{
  std::cout << "m3-content-demo: resolved\n";
  std::cout << "profile=" << content.profile_name() << '\n';
  std::cout << "revision=" << content.revision() << '\n';
  std::cout << "semantic_fingerprint=" << hex64(content.semantic_fingerprint()) << '\n';
  std::cout << "provenance_fingerprint=" << hex64(content.provenance_fingerprint()) << '\n';

  for (const auto& package : content.packages())
  {
    std::cout << "package id=" << package.id.value() << " version=" << package.version.canonical()
              << " contributor=" << package.contributor.value() << " namespaces=";
    for (std::size_t index = 0; index < package.owned_namespaces.size(); ++index)
    {
      if (index != 0u)
        std::cout << ',';
      std::cout << package.owned_namespaces[index].value();
    }
    std::cout << '\n';
  }

  for (const auto& record : content.definitions())
  {
    std::cout << "definition id=" << ct::content::definition_id(record.definition).canonical()
              << " family=" << ct::content::synthetic_family_name(record.definition);
    if (const auto* trait_value = std::get_if<SyntheticTraitDefinition>(&record.definition))
    {
      std::cout << " label=" << trait_value->label << " magnitude=" << trait_value->magnitude;
    }
    else
    {
      const auto& option_value = std::get<SyntheticOptionDefinition>(record.definition);
      std::cout << " label=" << option_value.label << " value=" << option_value.value << " trait=";
      if (option_value.trait.has_value())
        std::cout << option_value.trait->target.canonical();
      else
        std::cout << "none";
    }
    std::cout << '\n';
  }

  for (const auto& record : content.provenance_records())
  {
    std::cout << "provenance id=" << record.id.canonical() << " status=" << ct::content::to_string(record.status)
              << " history=";
    for (std::size_t index = 0; index < record.history.size(); ++index)
    {
      if (index != 0u)
        std::cout << ';';
      const auto& entry = record.history[index];
      std::cout << index << ':' << ct::content::to_string(entry.operation) << ':' << entry.contributor.value() << ':'
                << entry.package.value() << '@' << entry.version.canonical();
    }
    std::cout << '\n';
  }
}

bool show_refusals(PackageCatalog& catalog, std::shared_ptr<const ResolvedContent>& published)
{
  const ContentId ember_id = id_of("starlight.core:synthetic.trait/ember");

  {
    ContentId invalid;
    const ct::core::Status status = ContentId::parse("Bad Namespace:synthetic.trait/ember", invalid);
    if (status || status.diagnostics().empty() || status.diagnostics().front().code != "content.invalid_namespace")
      return false;
    std::cout << "refused_identity=" << status.diagnostics().front().code << '\n';
  }

  ContentPackage rogue = make_package("rogue_patch", "1.0.0", "rogue_author", "starlight.rogue");
  rogue.dependencies.push_back(PackageDependency{
    package_id_of("core_campaign"),
    ct::content::VersionConstraint{ct::content::VersionOperator::greater_equal, version_of("1.0.0")}, false});
  rogue.operations.push_back(
    ct::content::ContentOperation{ember_id, ct::content::SyntheticTraitOverlay{"Rogue Ember", std::nullopt}});
  require_ok(catalog.add(std::move(rogue)), "add rogue package");

  std::shared_ptr<const ResolvedContent> result = published;
  const ResolvedContent* pointer_before = result.get();
  const std::string revision_before = result->revision();
  const ct::core::Status conflict =
    ct::content::resolve_content(catalog, profile_with("conflict_profile", {"expansion_pack", "rogue_patch"}), result);
  if (conflict || conflict.diagnostics().empty() ||
      conflict.diagnostics().front().code != "content.composition_conflict")
    return false;
  if (result.get() != pointer_before || result->revision() != revision_before)
    return false;
  std::cout << "refused_conflict=" << conflict.diagnostics().front().code << '\n';
  std::cout << "preserved_revision=" << result->revision() << '\n';

  ContentPackage broken = make_package("broken_reference", "1.0.0", "reference_author", "starlight.bad");
  broken.definitions.push_back(SyntheticDefinition{option("starlight.bad:synthetic.option/broken", "Broken", 1,
                                                          trait_reference("starlight.bad:synthetic.trait/missing"))});
  require_ok(catalog.add(std::move(broken)), "add broken reference package");

  std::shared_ptr<const ResolvedContent> broken_result;
  const ct::core::Status reference_status =
    ct::content::resolve_content(catalog, profile_with("broken_profile", {"broken_reference"}), broken_result);
  if (reference_status || reference_status.diagnostics().empty() ||
      reference_status.diagnostics().front().code != "content.reference_unresolved" || broken_result != nullptr)
    return false;
  std::cout << "refused_reference=" << reference_status.diagnostics().front().code << '\n';
  published = std::move(result);
  return true;
}

} // namespace

int main()
{
  try
  {
    PackageCatalog catalog;
    if (!build_demo_catalog(catalog))
      return 1;
    std::shared_ptr<const ResolvedContent> content;
    require_ok(ct::content::resolve_content(catalog, profile_with("demo_profile", {"cosmetic_pack"}), content),
               "resolve demo profile");
    if (content == nullptr || content->packages().size() != 3u || content->definition_count() != 6u)
    {
      std::cerr << "m3-content-demo: unexpected resolved shape\n";
      return 1;
    }
    const auto* ember = content->find_trait(id_of("starlight.core:synthetic.trait/ember"));
    const auto* strike = content->find_option(id_of("starlight.core:synthetic.option/strike"));
    if (ember == nullptr || ember->label != "Ember II" || ember->magnitude != 25 || strike == nullptr ||
        strike->label != "Strike Prime" || strike->value != 8 || !strike->trait.has_value() ||
        strike->trait->target != id_of("starlight.core:synthetic.trait/aegis"))
    {
      std::cerr << "m3-content-demo: unexpected composed values\n";
      return 1;
    }
    const auto* ember_provenance = content->provenance(id_of("starlight.core:synthetic.trait/ember"));
    if (ember_provenance == nullptr || ember_provenance->history.size() != 3u ||
        ember_provenance->history[0].contributor != contributor_of("core_team") ||
        ember_provenance->history[1].contributor != contributor_of("mod_team") ||
        ember_provenance->history[2].contributor != contributor_of("art_team"))
    {
      std::cerr << "m3-content-demo: unexpected contributor history\n";
      return 1;
    }

    print_resolved(*content);
    if (!show_refusals(catalog, content))
    {
      std::cerr << "m3-content-demo: refusal demonstration failed\n";
      return 1;
    }
    std::cout << "m3-content-demo: complete\n";
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << "m3-content-demo: " << error.what() << '\n';
    return 1;
  }
}
