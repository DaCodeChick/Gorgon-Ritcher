#pragma once

#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

/// @brief Shared test fixture builders for content resolution and simulation integration
/// tests.
namespace TestM3Support
{

/// @brief Throws a fixture error from a failed resolution status.
/// @param status Non-ok status whose first diagnostic is reported.
/// @param context Context label prepended to the thrown text.
/// @throws std::runtime_error Always; contains context, diagnostic code and message.
[[noreturn]] inline void FailResolution(const CT::Core::Status& status, std::string_view context)
{
  const auto& diagnostic = status.Diagnostics().front();
  throw std::runtime_error(std::string(context) + ": " + diagnostic.code + ": " + diagnostic.message);
}

/// @brief Throws when fixture setup or resolution did not succeed.
/// @param status Status to check.
/// @param context Context label passed to `FailResolution`.
/// @throws std::runtime_error When `status` is non-ok.
inline void RequireOk(const CT::Core::Status& status, std::string_view context)
{
  if (!status)
    FailResolution(status, context);
}

/// @brief Parses a namespace literal or throws when the fixture literal is invalid.
inline CT::Content::ContentNamespace MakeNamespace(std::string_view text)
{
  CT::Content::ContentNamespace value;
  RequireOk(CT::Content::ParseContentNamespace(text, value), "parse fixture namespace");
  return value;
}

/// @brief Parses a family literal or throws when the fixture literal is invalid.
inline CT::Content::ContentFamily MakeFamily(std::string_view text)
{
  CT::Content::ContentFamily value;
  RequireOk(CT::Content::ParseContentFamily(text, value), "parse fixture family");
  return value;
}

/// @brief Parses a package identifier literal or throws when invalid.
inline CT::Content::PackageID MakePackageID(std::string_view text)
{
  CT::Content::PackageID value;
  RequireOk(CT::Content::ParsePackageID(text, value), "parse fixture package id");
  return value;
}

/// @brief Parses a contributor identifier literal or throws when invalid.
inline CT::Content::ContributorID MakeContributor(std::string_view text)
{
  CT::Content::ContributorID value;
  RequireOk(CT::Content::ParseContributorID(text, value), "parse fixture contributor");
  return value;
}

/// @brief Parses a version literal or throws when invalid.
inline CT::Content::PackageVersion MakeVersion(std::string_view text)
{
  CT::Content::PackageVersion value;
  RequireOk(CT::Content::PackageVersion::Parse(text, value), "parse fixture version");
  return value;
}

/// @brief Parses a version constraint literal or throws when invalid.
inline CT::Content::VersionConstraint MakeConstraint(std::string_view text)
{
  CT::Content::VersionConstraint value;
  RequireOk(CT::Content::ParseVersionConstraint(text, value), "parse fixture constraint");
  return value;
}

/// @brief Builds a synthetic trait identity from a namespace and local name.
inline CT::Content::ContentID MakeTraitID(std::string_view nameSpace, std::string_view localName)
{
  CT::Content::ContentID value;
  RequireOk(CT::Content::ContentID::Parse(std::string(nameSpace) + ":synthetic.trait/" + std::string(localName), value),
            "parse fixture trait id");
  return value;
}

/// @brief Builds a synthetic option identity from a namespace and local name.
inline CT::Content::ContentID MakeOptionID(std::string_view nameSpace, std::string_view localName)
{
  CT::Content::ContentID value;
  RequireOk(
    CT::Content::ContentID::Parse(std::string(nameSpace) + ":synthetic.option/" + std::string(localName), value),
    "parse fixture option id");
  return value;
}

/// @brief Builds a trait definition with valid identity and bounded label.
inline CT::Content::SyntheticTraitDefinition MakeTrait(std::string_view nameSpace, std::string_view localName,
                                                       std::string label, std::int64_t magnitude)
{
  CT::Content::SyntheticTraitDefinition value;
  value.id = MakeTraitID(nameSpace, localName);
  value.label = std::move(label);
  value.magnitude = magnitude;
  return value;
}

/// @brief Builds an option definition with optional trait reference.
inline CT::Content::SyntheticOptionDefinition
MakeOption(std::string_view nameSpace, std::string_view localName, std::string label, std::int64_t value,
           std::optional<CT::Content::ContentReference> trait = std::nullopt)
{
  CT::Content::SyntheticOptionDefinition result;
  result.id = MakeOptionID(nameSpace, localName);
  result.label = std::move(label);
  result.value = value;
  result.trait = std::move(trait);
  return result;
}

/// @brief Builds a typed synthetic trait reference.
inline CT::Content::ContentReference MakeTraitReference(std::string_view nameSpace, std::string_view localName)
{
  return CT::Content::ContentReference{MakeFamily("synthetic.trait"), MakeTraitID(nameSpace, localName)};
}

/// @brief Builds a synthetic package manifest with identity, version, contributor and namespaces.
inline CT::Content::ContentPackage MakePackage(std::string_view packageID, std::string_view version,
                                               std::string_view contributor, std::string_view nameSpace)
{
  CT::Content::ContentPackage package;
  package.id = MakePackageID(packageID);
  package.version = MakeVersion(version);
  package.contributor = MakeContributor(contributor);
  package.ownedNamespaces.push_back(MakeNamespace(nameSpace));
  return package;
}

/// @brief Creates a minimal immutable resolved content set for a fixture marker.
///
/// Used by tests that need distinct content revisions while consuming the resolved
/// content type. The marker is normalized into a valid local name; labels differ for
/// distinct markers so semantic revisions differ.
inline std::shared_ptr<const CT::Content::ResolvedContent> MakeFixtureContent(std::string_view marker)
{
  std::string localName = "fixture_";
  for (const char character : marker)
  {
    const bool allowed =
      (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_';
    if (allowed)
      localName.push_back(character);
    else if (character >= 'A' && character <= 'Z')
      localName.push_back(static_cast<char>(character - 'A' + 'a'));
    else
      localName.push_back('_');
  }
  if (localName.size() > 100u)
    localName.resize(100u);

  CT::Content::ContentPackage package = MakePackage("fixture", "1.0.0", "fixture_author", "fixture.ns");
  package.definitions.push_back(
    CT::Content::ContentDefinition{MakeTrait("fixture.ns", localName, std::string(marker), 1)});

  CT::Content::PackageCatalog catalog;
  RequireOk(catalog.Add(std::move(package)), "add fixture package");
  CT::Content::ContentProfile profile;
  profile.name = "fixture_profile";
  profile.packages.push_back(MakePackageID("fixture"));

  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  RequireOk(CT::Content::ResolveContent(catalog, profile, resolved), "resolve fixture content");
  if (resolved == nullptr)
    throw std::runtime_error("fixture resolution returned null content");
  return resolved;
}

} // namespace TestM3Support
