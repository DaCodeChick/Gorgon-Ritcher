#include "test_m3_common.hpp"
#include "test_m3_support.hpp"

#include <ct/content/identity.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{

using ct::content::ContentFamily;
using ct::content::ContentId;
using ct::content::ContentLimits;
using ct::content::ContentLocalName;
using ct::content::ContentNamespace;
using ct::content::ContentReference;
using ct::content::ContributorId;
using ct::content::PackageId;
using ct::content::PackageVersion;
using ct::content::SourceOrigin;
using ct::content::VersionConstraint;
using ct::content::VersionOperator;
using ct::core::ErrorCategory;

bool test_valid_identity_equality_ordering_and_namespace_isolation()
{
  ContentNamespace name_space;
  TEST_OK(ct::content::parse_content_namespace("starlight.schema", name_space));
  TEST_CHECK(name_space.valid());
  TEST_CHECK(name_space.value() == "starlight.schema");

  ContentFamily family;
  TEST_OK(ct::content::parse_content_family("synthetic.trait", family));
  TEST_CHECK(family.valid());
  TEST_CHECK(family.value() == "synthetic.trait");

  ContentLocalName local_name;
  TEST_OK(ct::content::parse_content_local_name("ember_spark", local_name));
  TEST_CHECK(local_name.valid());
  TEST_CHECK(local_name.value() == "ember_spark");

  ContentId id;
  TEST_OK(ContentId::parse("starlight.schema:synthetic.trait/ember_spark", id));
  TEST_CHECK(id.valid());
  TEST_CHECK(id.canonical() == "starlight.schema:synthetic.trait/ember_spark");
  TEST_CHECK(id.namespace_name() == name_space);
  TEST_CHECK(id.family() == family);
  TEST_CHECK(id.local_name() == local_name);

  // Typed identity is independent of package, contributor or storage context.
  ContentId same_id;
  TEST_OK(ContentId::parse("starlight.schema:synthetic.trait/ember_spark", same_id));
  TEST_CHECK(id == same_id);
  TEST_CHECK(std::hash<ContentId>{}(id) == std::hash<ContentId>{}(same_id));
  std::unordered_set<ContentId> identity_set;
  identity_set.insert(id);
  identity_set.insert(same_id);
  TEST_CHECK(identity_set.size() == 1u);

  ContentId isolated_namespace;
  TEST_OK(ContentId::parse("zeta.schema:synthetic.trait/ember_spark", isolated_namespace));
  TEST_CHECK(id != isolated_namespace);
  TEST_CHECK(id < isolated_namespace);
  TEST_CHECK(!(isolated_namespace < id));

  ContentId other_family;
  TEST_OK(ContentId::parse("starlight.schema:synthetic.option/ember_spark", other_family));
  ContentId other_local;
  TEST_OK(ContentId::parse("starlight.schema:synthetic.trait/dawn", other_local));
  TEST_CHECK(other_family < id);
  TEST_CHECK(other_family < other_local);
  TEST_CHECK(other_local < id);

  std::set<ContentId> ordered_ids;
  ordered_ids.insert(isolated_namespace);
  ordered_ids.insert(other_local);
  ordered_ids.insert(id);
  ordered_ids.insert(other_family);
  const std::vector<ContentId> expected{other_family, other_local, id, isolated_namespace};
  TEST_CHECK(std::vector<ContentId>(ordered_ids.begin(), ordered_ids.end()) == expected);

  const ContentId invalid;
  TEST_CHECK(!invalid.valid());
  TEST_CHECK(invalid.canonical().empty());
  TEST_CHECK(invalid < id);
  TEST_CHECK(!(id < invalid));

  PackageId package_id;
  TEST_OK(ct::content::parse_package_id("core_rules", package_id));
  TEST_CHECK(package_id.valid());
  TEST_CHECK(package_id.value() == "core_rules");
  PackageId same_package_id;
  TEST_OK(ct::content::parse_package_id("core_rules", same_package_id));
  TEST_CHECK(package_id == same_package_id);
  TEST_CHECK(std::hash<PackageId>{}(package_id) == std::hash<PackageId>{}(same_package_id));

  ContributorId contributor_id;
  TEST_OK(ct::content::parse_contributor_id("alice", contributor_id));
  TEST_CHECK(contributor_id.valid());
  TEST_CHECK(contributor_id.value() == "alice");
  TEST_CHECK(std::hash<ContributorId>{}(contributor_id) == std::hash<ContributorId>{}(contributor_id));

  // Numeric local tokens are not accepted as semantic identities.
  TEST_ERROR(ContentId::parse("starlight.schema:synthetic.trait/123", id), ErrorCategory::validation,
             "content.invalid_local_name");
  TEST_ERROR(ContentId::parse("0x40:synthetic.trait/name", id), ErrorCategory::validation, "content.invalid_namespace");
  TEST_CHECK(id.canonical() == "starlight.schema:synthetic.trait/ember_spark");
  return true;
}

bool test_invalid_identity_diagnostics_and_bounds()
{
  ContentNamespace namespace_out;
  TEST_OK(ct::content::parse_content_namespace("kept.ns", namespace_out));
  const std::vector<std::string> bad_namespaces{
    "", "Upper", "1leading", "has space", "double..dot", ".leading", "trailing.", "has-dash", "a:b", "a/b", "a\nb"};
  for (const std::string& text : bad_namespaces)
  {
    TEST_ERROR(ct::content::parse_content_namespace(text, namespace_out), ErrorCategory::validation,
               "content.invalid_namespace");
    TEST_CHECK(namespace_out.value() == "kept.ns");
  }

  ContentFamily family_out;
  TEST_OK(ct::content::parse_content_family("kept.family", family_out));
  for (const std::string& text : std::vector<std::string>{"", "Bad", "a..b", "a.", "a b", "1a.b"})
  {
    TEST_ERROR(ct::content::parse_content_family(text, family_out), ErrorCategory::validation,
               "content.invalid_family");
    TEST_CHECK(family_out.value() == "kept.family");
  }

  ContentLocalName local_out;
  TEST_OK(ct::content::parse_content_local_name("kept_local", local_out));
  for (const std::string& text : std::vector<std::string>{"", "Upper", "with-dash", "with.dot", "slash/name", "1digit",
                                                          "space name", "tab\tname"})
  {
    TEST_ERROR(ct::content::parse_content_local_name(text, local_out), ErrorCategory::validation,
               "content.invalid_local_name");
    TEST_CHECK(local_out.value() == "kept_local");
  }

  ContentId id_out;
  TEST_OK(ContentId::parse("kept.ns:synthetic.trait/kept", id_out));
  TEST_ERROR(ContentId::parse("", id_out), ErrorCategory::validation, "content.invalid_identity");
  TEST_ERROR(ContentId::parse("no-colon", id_out), ErrorCategory::validation, "content.invalid_identity");
  TEST_ERROR(ContentId::parse("ns:no-slash", id_out), ErrorCategory::validation, "content.invalid_identity");
  TEST_ERROR(ContentId::parse("ns:family/name/extra", id_out), ErrorCategory::validation, "content.invalid_identity");
  TEST_ERROR(ContentId::parse("a:b:c/family/name", id_out), ErrorCategory::validation, "content.invalid_identity");
  TEST_ERROR(ContentId::parse("Ns:synthetic.trait/name", id_out), ErrorCategory::validation,
             "content.invalid_namespace");
  TEST_ERROR(ContentId::parse("ns:Family/name", id_out), ErrorCategory::validation, "content.invalid_family");
  TEST_ERROR(ContentId::parse("ns:synthetic.trait/Bad", id_out), ErrorCategory::validation,
             "content.invalid_local_name");
  TEST_CHECK(id_out.canonical() == "kept.ns:synthetic.trait/kept");

  PackageId package_out;
  TEST_OK(ct::content::parse_package_id("kept", package_out));
  TEST_ERROR(ct::content::parse_package_id("", package_out), ErrorCategory::validation, "content.invalid_package_id");
  TEST_ERROR(ct::content::parse_package_id("Bad-Id", package_out), ErrorCategory::validation,
             "content.invalid_package_id");
  TEST_CHECK(package_out.value() == "kept");

  ContributorId contributor_out;
  TEST_OK(ct::content::parse_contributor_id("kept", contributor_out));
  TEST_ERROR(ct::content::parse_contributor_id("", contributor_out), ErrorCategory::validation,
             "content.invalid_contributor");
  TEST_ERROR(ct::content::parse_contributor_id("bad.name", contributor_out), ErrorCategory::validation,
             "content.invalid_contributor");
  TEST_CHECK(contributor_out.value() == "kept");

  // Component limits are configurable and enforced without echoing unbounded input.
  ContentLimits tight;
  tight.max_namespace_length = 8;
  tight.max_local_name_length = 6;
  tight.max_package_id_length = 4;
  TEST_ERROR(ct::content::parse_content_namespace("abcdefghij", namespace_out, tight), ErrorCategory::validation,
             "content.invalid_namespace");
  TEST_ERROR(ct::content::parse_content_local_name("abcdefg", local_out, tight), ErrorCategory::validation,
             "content.invalid_local_name");
  TEST_ERROR(ct::content::parse_package_id("abcde", package_out, tight), ErrorCategory::validation,
             "content.invalid_package_id");

  std::string long_name(4000u, 'a');
  const ct::core::Status long_status = ct::content::parse_content_namespace(long_name, namespace_out);
  TEST_ERROR(long_status, ErrorCategory::validation, "content.invalid_namespace");
  TEST_CHECK(long_status.diagnostics().front().message.size() < 300u);
  TEST_CHECK(long_status.diagnostics().front().message.find("...") != std::string::npos);
  TEST_CHECK(namespace_out.value() == "kept.ns");

  ContentLimits raised;
  raised.max_namespace_length = 256;
  std::string long_namespace(200u, 'a');
  TEST_OK(ct::content::parse_content_namespace(long_namespace, namespace_out, raised));
  TEST_CHECK(namespace_out.value() == long_namespace);
  return true;
}

bool test_versions_constraints_and_source_origins()
{
  PackageVersion version;
  TEST_OK(PackageVersion::parse("1.10.2", version));
  TEST_CHECK(version.valid());
  TEST_CHECK(version.major() == 1u);
  TEST_CHECK(version.minor() == 10u);
  TEST_CHECK(version.patch() == 2u);
  TEST_CHECK(version.canonical() == "1.10.2");

  PackageVersion other;
  TEST_OK(PackageVersion::parse("1.2.99", other));
  TEST_CHECK(other < version);
  PackageVersion zero;
  TEST_OK(PackageVersion::parse("0.0.0", zero));
  TEST_CHECK(zero < other);
  TEST_CHECK(version > zero);
  TEST_CHECK(std::hash<PackageVersion>{}(version) == std::hash<PackageVersion>{}(version));

  TEST_ERROR(PackageVersion::parse("", version), ErrorCategory::validation, "content.invalid_version");
  TEST_CHECK(version.canonical() == "1.10.2");
  for (const std::string text : {"1", "1.2", "1.2.3.4", "01.2.3", "1.02.3", "1.2.03", "-1.2.3", "+1.2.3", " 1.2.3",
                                 "1.2.3 ", "a.b.c", "1.2.x", "18446744073709551616.0.0"})
  {
    TEST_ERROR(PackageVersion::parse(text, version), ErrorCategory::validation, "content.invalid_version");
    TEST_CHECK(version.canonical() == "1.10.2");
  }
  const PackageVersion invalid_version;
  TEST_CHECK(!invalid_version.valid());
  TEST_CHECK(invalid_version < zero);

  VersionConstraint constraint;
  TEST_OK(ct::content::parse_version_constraint("any", constraint));
  TEST_CHECK(constraint.op == VersionOperator::any);
  TEST_CHECK(constraint.canonical() == "any");
  TEST_CHECK(constraint.matches(zero));
  TEST_CHECK(constraint.matches(version));
  TEST_CHECK(!constraint.matches(invalid_version));

  TEST_OK(ct::content::parse_version_constraint("1.2.3", constraint));
  TEST_CHECK(constraint.op == VersionOperator::equal);
  TEST_CHECK(constraint.canonical() == "=1.2.3");
  TEST_CHECK(constraint.matches(other) == false);
  PackageVersion exact;
  TEST_OK(PackageVersion::parse("1.2.3", exact));
  TEST_CHECK(constraint.matches(exact));

  TEST_OK(ct::content::parse_version_constraint(">=1.0.0", constraint));
  TEST_CHECK(constraint.canonical() == ">=1.0.0");
  TEST_CHECK(constraint.matches(exact));
  TEST_CHECK(constraint.matches(version));
  TEST_CHECK(!constraint.matches(zero));

  TEST_OK(ct::content::parse_version_constraint(">1.0.0", constraint));
  TEST_CHECK(constraint.canonical() == ">1.0.0");
  TEST_CHECK(constraint.matches(exact));
  TEST_CHECK(constraint.matches(other));
  TEST_CHECK(!constraint.matches(zero));

  TEST_OK(ct::content::parse_version_constraint("<=1.2.3", constraint));
  TEST_CHECK(constraint.canonical() == "<=1.2.3");
  TEST_CHECK(constraint.matches(exact));
  TEST_CHECK(constraint.matches(zero));
  TEST_CHECK(!constraint.matches(version));

  TEST_OK(ct::content::parse_version_constraint("<1.2.3", constraint));
  TEST_CHECK(constraint.canonical() == "<1.2.3");
  TEST_CHECK(!constraint.matches(exact));
  TEST_CHECK(constraint.matches(zero));

  TEST_OK(ct::content::parse_version_constraint("=1.2.3", constraint));
  TEST_CHECK(constraint.canonical() == "=1.2.3");
  TEST_CHECK(constraint.matches(exact));

  for (const std::string text : {"", ">=", "=>1.2.3", ">= 1.2.3", "1.2.3,<2.0.0", "~1.2.3", "1.2", "1.2.3 "})
  {
    TEST_ERROR(ct::content::parse_version_constraint(text, constraint), ErrorCategory::validation,
               "content.invalid_version_constraint");
    TEST_CHECK(constraint.canonical() == "=1.2.3");
  }

  TEST_OK(ct::content::validate_source_origin(SourceOrigin{"authored", ""}));
  TEST_OK(ct::content::validate_source_origin(SourceOrigin{"converted", "maps/zone_01.json"}));
  TEST_OK(ct::content::validate_source_origin(SourceOrigin{"imported", "records/a-b/c.d"}));

  const std::vector<SourceOrigin> bad_origins{
    SourceOrigin{"", ""},         SourceOrigin{"Bad", ""},         SourceOrigin{"has space", ""},
    SourceOrigin{"kind", "/abs"}, SourceOrigin{"kind", "C:/file"}, SourceOrigin{"kind", ".."},
    SourceOrigin{"kind", "../x"}, SourceOrigin{"kind", "a/../b"},  SourceOrigin{"kind", "a\\b"},
    SourceOrigin{"kind", "a//b"}, SourceOrigin{"kind", "a/"},      SourceOrigin{"kind", "file name"},
    SourceOrigin{"kind", "a:b"},  SourceOrigin{"kind", "a\nb"},    SourceOrigin{"kind", "a?b"},
  };
  for (const SourceOrigin& origin : bad_origins)
    TEST_ERROR(ct::content::validate_source_origin(origin), ErrorCategory::validation, "content.invalid_origin");

  ContentLimits limits;
  limits.max_origin_kind_length = 4;
  limits.max_origin_locator_length = 8;
  TEST_ERROR(ct::content::validate_source_origin(SourceOrigin{"kinds", ""}, limits), ErrorCategory::validation,
             "content.invalid_origin");
  TEST_ERROR(ct::content::validate_source_origin(SourceOrigin{"kind", "abcdefghi"}, limits), ErrorCategory::validation,
             "content.invalid_origin");
  return true;
}

bool test_reference_shape()
{
  const ContentReference valid{test_m3_support::make_family("synthetic.trait"),
                               test_m3_support::make_trait_id("demo.ns", "target")};
  TEST_CHECK(valid.structurally_valid());
  const ContentReference default_reference;
  TEST_CHECK(!default_reference.structurally_valid());
  const ContentReference wrong_family{test_m3_support::make_family("synthetic.option"),
                                      test_m3_support::make_trait_id("demo.ns", "target")};
  TEST_CHECK(wrong_family.structurally_valid());
  TEST_CHECK(wrong_family.expected_family != valid.expected_family);
  TEST_CHECK(wrong_family.target == valid.target);
  return true;
}

} // namespace

int main()
{
  if (!test_valid_identity_equality_ordering_and_namespace_isolation())
    return 1;
  if (!test_invalid_identity_diagnostics_and_bounds())
    return 2;
  if (!test_versions_constraints_and_source_origins())
    return 3;
  if (!test_reference_shape())
    return 4;
  return 0;
}
