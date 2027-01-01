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
namespace test_m3_support
{

/// @brief Throws a fixture error from a failed resolution status.
/// @param status Non-ok status whose first diagnostic is reported.
/// @param context Context label prepended to the thrown text.
/// @throws std::runtime_error Always; contains context, diagnostic code and message.
[[noreturn]] inline void fail_resolution(const ct::core::Status& status, std::string_view context)
{
  const auto& diagnostic = status.diagnostics().front();
  throw std::runtime_error(std::string(context) + ": " + diagnostic.code + ": " + diagnostic.message);
}

/// @brief Throws when fixture setup or resolution did not succeed.
/// @param status Status to check.
/// @param context Context label passed to `fail_resolution`.
/// @throws std::runtime_error When `status` is non-ok.
inline void require_ok(const ct::core::Status& status, std::string_view context)
{
  if (!status)
    fail_resolution(status, context);
}

/// @brief Parses a namespace literal or throws when the fixture literal is invalid.
inline ct::content::ContentNamespace make_namespace(std::string_view text)
{
  ct::content::ContentNamespace value;
  require_ok(ct::content::parse_content_namespace(text, value), "parse fixture namespace");
  return value;
}

/// @brief Parses a family literal or throws when the fixture literal is invalid.
inline ct::content::ContentFamily make_family(std::string_view text)
{
  ct::content::ContentFamily value;
  require_ok(ct::content::parse_content_family(text, value), "parse fixture family");
  return value;
}

/// @brief Parses a package identifier literal or throws when invalid.
inline ct::content::PackageId make_package_id(std::string_view text)
{
  ct::content::PackageId value;
  require_ok(ct::content::parse_package_id(text, value), "parse fixture package id");
  return value;
}

/// @brief Parses a contributor identifier literal or throws when invalid.
inline ct::content::ContributorId make_contributor(std::string_view text)
{
  ct::content::ContributorId value;
  require_ok(ct::content::parse_contributor_id(text, value), "parse fixture contributor");
  return value;
}

/// @brief Parses a version literal or throws when invalid.
inline ct::content::PackageVersion make_version(std::string_view text)
{
  ct::content::PackageVersion value;
  require_ok(ct::content::PackageVersion::parse(text, value), "parse fixture version");
  return value;
}

/// @brief Parses a version constraint literal or throws when invalid.
inline ct::content::VersionConstraint make_constraint(std::string_view text)
{
  ct::content::VersionConstraint value;
  require_ok(ct::content::parse_version_constraint(text, value), "parse fixture constraint");
  return value;
}

/// @brief Builds a synthetic trait identity from a namespace and local name.
inline ct::content::ContentId make_trait_id(std::string_view name_space, std::string_view local_name)
{
  ct::content::ContentId value;
  require_ok(
    ct::content::ContentId::parse(std::string(name_space) + ":synthetic.trait/" + std::string(local_name), value),
    "parse fixture trait id");
  return value;
}

/// @brief Builds a synthetic option identity from a namespace and local name.
inline ct::content::ContentId make_option_id(std::string_view name_space, std::string_view local_name)
{
  ct::content::ContentId value;
  require_ok(
    ct::content::ContentId::parse(std::string(name_space) + ":synthetic.option/" + std::string(local_name), value),
    "parse fixture option id");
  return value;
}

/// @brief Builds a trait definition with valid identity and bounded label.
inline ct::content::SyntheticTraitDefinition make_trait(std::string_view name_space, std::string_view local_name,
                                                        std::string label, std::int64_t magnitude)
{
  ct::content::SyntheticTraitDefinition value;
  value.id = make_trait_id(name_space, local_name);
  value.label = std::move(label);
  value.magnitude = magnitude;
  return value;
}

/// @brief Builds an option definition with optional trait reference.
inline ct::content::SyntheticOptionDefinition
make_option(std::string_view name_space, std::string_view local_name, std::string label, std::int64_t value,
            std::optional<ct::content::ContentReference> trait = std::nullopt)
{
  ct::content::SyntheticOptionDefinition result;
  result.id = make_option_id(name_space, local_name);
  result.label = std::move(label);
  result.value = value;
  result.trait = std::move(trait);
  return result;
}

/// @brief Builds a typed synthetic trait reference.
inline ct::content::ContentReference make_trait_reference(std::string_view name_space, std::string_view local_name)
{
  return ct::content::ContentReference{make_family("synthetic.trait"), make_trait_id(name_space, local_name)};
}

/// @brief Builds a synthetic package manifest with identity, version, contributor and namespaces.
inline ct::content::ContentPackage make_package(std::string_view package_id, std::string_view version,
                                                std::string_view contributor, std::string_view name_space)
{
  ct::content::ContentPackage package;
  package.id = make_package_id(package_id);
  package.version = make_version(version);
  package.contributor = make_contributor(contributor);
  package.owned_namespaces.push_back(make_namespace(name_space));
  return package;
}

/// @brief Creates a minimal immutable resolved content set for a fixture marker.
///
/// Used by tests that need distinct content revisions while consuming the resolved
/// content type. The marker is normalized into a valid local name; labels differ for
/// distinct markers so semantic revisions differ.
inline std::shared_ptr<const ct::content::ResolvedContent> make_fixture_content(std::string_view marker)
{
  std::string local_name = "fixture_";
  for (const char character : marker)
  {
    const bool allowed =
      (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_';
    if (allowed)
      local_name.push_back(character);
    else if (character >= 'A' && character <= 'Z')
      local_name.push_back(static_cast<char>(character - 'A' + 'a'));
    else
      local_name.push_back('_');
  }
  if (local_name.size() > 100u)
    local_name.resize(100u);

  ct::content::ContentPackage package = make_package("fixture", "1.0.0", "fixture_author", "fixture.ns");
  package.definitions.push_back(
    ct::content::SyntheticDefinition{make_trait("fixture.ns", local_name, std::string(marker), 1)});

  ct::content::PackageCatalog catalog;
  require_ok(catalog.add(std::move(package)), "add fixture package");
  ct::content::ContentProfile profile;
  profile.name = "fixture_profile";
  profile.packages.push_back(make_package_id("fixture"));

  std::shared_ptr<const ct::content::ResolvedContent> resolved;
  require_ok(ct::content::resolve_content(catalog, profile, resolved), "resolve fixture content");
  if (resolved == nullptr)
    throw std::runtime_error("fixture resolution returned null content");
  return resolved;
}

} // namespace test_m3_support
