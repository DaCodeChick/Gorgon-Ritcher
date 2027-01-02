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

using CT::Content::ContentFamily;
using CT::Content::ContentID;
using CT::Content::ContentLimits;
using CT::Content::ContentLocalName;
using CT::Content::ContentNamespace;
using CT::Content::ContentReference;
using CT::Content::ContributorID;
using CT::Content::PackageID;
using CT::Content::PackageVersion;
using CT::Content::SourceOrigin;
using CT::Content::VersionConstraint;
using CT::Content::VersionOperator;
using CT::Core::ErrorCategory;

bool TestValidIdentityEqualityOrderingAndNamespaceIsolation()
{
  ContentNamespace nameSpace;
  TEST_OK(CT::Content::ParseContentNamespace("starlight.schema", nameSpace));
  TEST_CHECK(nameSpace.Valid());
  TEST_CHECK(nameSpace.Value() == "starlight.schema");

  ContentFamily family;
  TEST_OK(CT::Content::ParseContentFamily("synthetic.trait", family));
  TEST_CHECK(family.Valid());
  TEST_CHECK(family.Value() == "synthetic.trait");

  ContentLocalName localName;
  TEST_OK(CT::Content::ParseContentLocalName("ember_spark", localName));
  TEST_CHECK(localName.Valid());
  TEST_CHECK(localName.Value() == "ember_spark");

  ContentID id;
  TEST_OK(ContentID::Parse("starlight.schema:synthetic.trait/ember_spark", id));
  TEST_CHECK(id.Valid());
  TEST_CHECK(id.Canonical() == "starlight.schema:synthetic.trait/ember_spark");
  TEST_CHECK(id.NamespaceName() == nameSpace);
  TEST_CHECK(id.Family() == family);
  TEST_CHECK(id.LocalName() == localName);

  // Typed identity is independent of package, contributor or storage context.
  ContentID sameID;
  TEST_OK(ContentID::Parse("starlight.schema:synthetic.trait/ember_spark", sameID));
  TEST_CHECK(id == sameID);
  TEST_CHECK(std::hash<ContentID>{}(id) == std::hash<ContentID>{}(sameID));
  std::unordered_set<ContentID> identitySet;
  identitySet.insert(id);
  identitySet.insert(sameID);
  TEST_CHECK(identitySet.size() == 1u);

  ContentID isolatedNamespace;
  TEST_OK(ContentID::Parse("zeta.schema:synthetic.trait/ember_spark", isolatedNamespace));
  TEST_CHECK(id != isolatedNamespace);
  TEST_CHECK(id < isolatedNamespace);
  TEST_CHECK(!(isolatedNamespace < id));

  ContentID otherFamily;
  TEST_OK(ContentID::Parse("starlight.schema:synthetic.option/ember_spark", otherFamily));
  ContentID otherLocal;
  TEST_OK(ContentID::Parse("starlight.schema:synthetic.trait/dawn", otherLocal));
  TEST_CHECK(otherFamily < id);
  TEST_CHECK(otherFamily < otherLocal);
  TEST_CHECK(otherLocal < id);

  std::set<ContentID> orderedIds;
  orderedIds.insert(isolatedNamespace);
  orderedIds.insert(otherLocal);
  orderedIds.insert(id);
  orderedIds.insert(otherFamily);
  const std::vector<ContentID> expected{otherFamily, otherLocal, id, isolatedNamespace};
  TEST_CHECK(std::vector<ContentID>(orderedIds.begin(), orderedIds.end()) == expected);

  const ContentID invalid;
  TEST_CHECK(!invalid.Valid());
  TEST_CHECK(invalid.Canonical().empty());
  TEST_CHECK(invalid < id);
  TEST_CHECK(!(id < invalid));

  PackageID packageID;
  TEST_OK(CT::Content::ParsePackageID("core_rules", packageID));
  TEST_CHECK(packageID.Valid());
  TEST_CHECK(packageID.Value() == "core_rules");
  PackageID samePackageID;
  TEST_OK(CT::Content::ParsePackageID("core_rules", samePackageID));
  TEST_CHECK(packageID == samePackageID);
  TEST_CHECK(std::hash<PackageID>{}(packageID) == std::hash<PackageID>{}(samePackageID));

  ContributorID contributorID;
  TEST_OK(CT::Content::ParseContributorID("alice", contributorID));
  TEST_CHECK(contributorID.Valid());
  TEST_CHECK(contributorID.Value() == "alice");
  TEST_CHECK(std::hash<ContributorID>{}(contributorID) == std::hash<ContributorID>{}(contributorID));

  // Numeric local tokens are not accepted as semantic identities.
  TEST_ERROR(ContentID::Parse("starlight.schema:synthetic.trait/123", id), ErrorCategory::Validation,
             "content.invalid_local_name");
  TEST_ERROR(ContentID::Parse("0x40:synthetic.trait/name", id), ErrorCategory::Validation, "content.invalid_namespace");
  TEST_CHECK(id.Canonical() == "starlight.schema:synthetic.trait/ember_spark");
  return true;
}

bool TestInvalidIdentityDiagnosticsAndBounds()
{
  ContentNamespace namespaceOut;
  TEST_OK(CT::Content::ParseContentNamespace("kept.ns", namespaceOut));
  const std::vector<std::string> badNamespaces{
    "", "Upper", "1leading", "has space", "double..dot", ".leading", "trailing.", "has-dash", "a:b", "a/b", "a\nb"};
  for (const std::string& text : badNamespaces)
  {
    TEST_ERROR(CT::Content::ParseContentNamespace(text, namespaceOut), ErrorCategory::Validation,
               "content.invalid_namespace");
    TEST_CHECK(namespaceOut.Value() == "kept.ns");
  }

  ContentFamily familyOut;
  TEST_OK(CT::Content::ParseContentFamily("kept.family", familyOut));
  for (const std::string& text : std::vector<std::string>{"", "Bad", "a..b", "a.", "a b", "1a.b"})
  {
    TEST_ERROR(CT::Content::ParseContentFamily(text, familyOut), ErrorCategory::Validation, "content.invalid_family");
    TEST_CHECK(familyOut.Value() == "kept.family");
  }

  ContentLocalName localOut;
  TEST_OK(CT::Content::ParseContentLocalName("kept_local", localOut));
  for (const std::string& text : std::vector<std::string>{"", "Upper", "with-dash", "with.dot", "slash/name", "1digit",
                                                          "space name", "tab\tname"})
  {
    TEST_ERROR(CT::Content::ParseContentLocalName(text, localOut), ErrorCategory::Validation,
               "content.invalid_local_name");
    TEST_CHECK(localOut.Value() == "kept_local");
  }

  ContentID idOut;
  TEST_OK(ContentID::Parse("kept.ns:synthetic.trait/kept", idOut));
  TEST_ERROR(ContentID::Parse("", idOut), ErrorCategory::Validation, "content.invalid_identity");
  TEST_ERROR(ContentID::Parse("no-colon", idOut), ErrorCategory::Validation, "content.invalid_identity");
  TEST_ERROR(ContentID::Parse("ns:no-slash", idOut), ErrorCategory::Validation, "content.invalid_identity");
  TEST_ERROR(ContentID::Parse("ns:family/name/extra", idOut), ErrorCategory::Validation, "content.invalid_identity");
  TEST_ERROR(ContentID::Parse("a:b:c/family/name", idOut), ErrorCategory::Validation, "content.invalid_identity");
  TEST_ERROR(ContentID::Parse("Ns:synthetic.trait/name", idOut), ErrorCategory::Validation,
             "content.invalid_namespace");
  TEST_ERROR(ContentID::Parse("ns:Family/name", idOut), ErrorCategory::Validation, "content.invalid_family");
  TEST_ERROR(ContentID::Parse("ns:synthetic.trait/Bad", idOut), ErrorCategory::Validation,
             "content.invalid_local_name");
  TEST_CHECK(idOut.Canonical() == "kept.ns:synthetic.trait/kept");

  PackageID packageOut;
  TEST_OK(CT::Content::ParsePackageID("kept", packageOut));
  TEST_ERROR(CT::Content::ParsePackageID("", packageOut), ErrorCategory::Validation, "content.invalid_package_id");
  TEST_ERROR(CT::Content::ParsePackageID("Bad-Id", packageOut), ErrorCategory::Validation,
             "content.invalid_package_id");
  TEST_CHECK(packageOut.Value() == "kept");

  ContributorID contributorOut;
  TEST_OK(CT::Content::ParseContributorID("kept", contributorOut));
  TEST_ERROR(CT::Content::ParseContributorID("", contributorOut), ErrorCategory::Validation,
             "content.invalid_contributor");
  TEST_ERROR(CT::Content::ParseContributorID("bad.name", contributorOut), ErrorCategory::Validation,
             "content.invalid_contributor");
  TEST_CHECK(contributorOut.Value() == "kept");

  // Component limits are configurable and enforced without echoing unbounded input.
  ContentLimits tight;
  tight.maxNamespaceLength = 8;
  tight.maxLocalNameLength = 6;
  tight.maxPackageIDLength = 4;
  TEST_ERROR(CT::Content::ParseContentNamespace("abcdefghij", namespaceOut, tight), ErrorCategory::Validation,
             "content.invalid_namespace");
  TEST_ERROR(CT::Content::ParseContentLocalName("abcdefg", localOut, tight), ErrorCategory::Validation,
             "content.invalid_local_name");
  TEST_ERROR(CT::Content::ParsePackageID("abcde", packageOut, tight), ErrorCategory::Validation,
             "content.invalid_package_id");

  std::string longName(4000u, 'a');
  const CT::Core::Status longStatus = CT::Content::ParseContentNamespace(longName, namespaceOut);
  TEST_ERROR(longStatus, ErrorCategory::Validation, "content.invalid_namespace");
  TEST_CHECK(longStatus.Diagnostics().front().message.size() < 300u);
  TEST_CHECK(longStatus.Diagnostics().front().message.find("...") != std::string::npos);
  TEST_CHECK(namespaceOut.Value() == "kept.ns");

  ContentLimits raised;
  raised.maxNamespaceLength = 256;
  std::string longNamespace(200u, 'a');
  TEST_OK(CT::Content::ParseContentNamespace(longNamespace, namespaceOut, raised));
  TEST_CHECK(namespaceOut.Value() == longNamespace);
  return true;
}

bool TestVersionsConstraintsAndSourceOrigins()
{
  PackageVersion version;
  TEST_OK(PackageVersion::Parse("1.10.2", version));
  TEST_CHECK(version.Valid());
  TEST_CHECK(version.Major() == 1u);
  TEST_CHECK(version.Minor() == 10u);
  TEST_CHECK(version.Patch() == 2u);
  TEST_CHECK(version.Canonical() == "1.10.2");

  PackageVersion other;
  TEST_OK(PackageVersion::Parse("1.2.99", other));
  TEST_CHECK(other < version);
  PackageVersion zero;
  TEST_OK(PackageVersion::Parse("0.0.0", zero));
  TEST_CHECK(zero < other);
  TEST_CHECK(version > zero);
  TEST_CHECK(std::hash<PackageVersion>{}(version) == std::hash<PackageVersion>{}(version));

  TEST_ERROR(PackageVersion::Parse("", version), ErrorCategory::Validation, "content.invalid_version");
  TEST_CHECK(version.Canonical() == "1.10.2");
  for (const std::string text : {"1", "1.2", "1.2.3.4", "01.2.3", "1.02.3", "1.2.03", "-1.2.3", "+1.2.3", " 1.2.3",
                                 "1.2.3 ", "a.b.c", "1.2.x", "18446744073709551616.0.0"})
  {
    TEST_ERROR(PackageVersion::Parse(text, version), ErrorCategory::Validation, "content.invalid_version");
    TEST_CHECK(version.Canonical() == "1.10.2");
  }
  const PackageVersion invalidVersion;
  TEST_CHECK(!invalidVersion.Valid());
  TEST_CHECK(invalidVersion < zero);

  VersionConstraint constraint;
  TEST_OK(CT::Content::ParseVersionConstraint("any", constraint));
  TEST_CHECK(constraint.op == VersionOperator::Any);
  TEST_CHECK(constraint.Canonical() == "any");
  TEST_CHECK(constraint.Matches(zero));
  TEST_CHECK(constraint.Matches(version));
  TEST_CHECK(!constraint.Matches(invalidVersion));

  TEST_OK(CT::Content::ParseVersionConstraint("1.2.3", constraint));
  TEST_CHECK(constraint.op == VersionOperator::Equal);
  TEST_CHECK(constraint.Canonical() == "=1.2.3");
  TEST_CHECK(constraint.Matches(other) == false);
  PackageVersion exact;
  TEST_OK(PackageVersion::Parse("1.2.3", exact));
  TEST_CHECK(constraint.Matches(exact));

  TEST_OK(CT::Content::ParseVersionConstraint(">=1.0.0", constraint));
  TEST_CHECK(constraint.Canonical() == ">=1.0.0");
  TEST_CHECK(constraint.Matches(exact));
  TEST_CHECK(constraint.Matches(version));
  TEST_CHECK(!constraint.Matches(zero));

  TEST_OK(CT::Content::ParseVersionConstraint(">1.0.0", constraint));
  TEST_CHECK(constraint.Canonical() == ">1.0.0");
  TEST_CHECK(constraint.Matches(exact));
  TEST_CHECK(constraint.Matches(other));
  TEST_CHECK(!constraint.Matches(zero));

  TEST_OK(CT::Content::ParseVersionConstraint("<=1.2.3", constraint));
  TEST_CHECK(constraint.Canonical() == "<=1.2.3");
  TEST_CHECK(constraint.Matches(exact));
  TEST_CHECK(constraint.Matches(zero));
  TEST_CHECK(!constraint.Matches(version));

  TEST_OK(CT::Content::ParseVersionConstraint("<1.2.3", constraint));
  TEST_CHECK(constraint.Canonical() == "<1.2.3");
  TEST_CHECK(!constraint.Matches(exact));
  TEST_CHECK(constraint.Matches(zero));

  TEST_OK(CT::Content::ParseVersionConstraint("=1.2.3", constraint));
  TEST_CHECK(constraint.Canonical() == "=1.2.3");
  TEST_CHECK(constraint.Matches(exact));

  for (const std::string text : {"", ">=", "=>1.2.3", ">= 1.2.3", "1.2.3,<2.0.0", "~1.2.3", "1.2", "1.2.3 "})
  {
    TEST_ERROR(CT::Content::ParseVersionConstraint(text, constraint), ErrorCategory::Validation,
               "content.invalid_version_constraint");
    TEST_CHECK(constraint.Canonical() == "=1.2.3");
  }

  TEST_OK(CT::Content::ValidateSourceOrigin(SourceOrigin{"authored", ""}));
  TEST_OK(CT::Content::ValidateSourceOrigin(SourceOrigin{"converted", "maps/zone_01.json"}));
  TEST_OK(CT::Content::ValidateSourceOrigin(SourceOrigin{"imported", "records/a-b/c.d"}));

  const std::vector<SourceOrigin> badOrigins{
    SourceOrigin{"", ""},         SourceOrigin{"Bad", ""},         SourceOrigin{"has space", ""},
    SourceOrigin{"kind", "/abs"}, SourceOrigin{"kind", "C:/file"}, SourceOrigin{"kind", ".."},
    SourceOrigin{"kind", "../x"}, SourceOrigin{"kind", "a/../b"},  SourceOrigin{"kind", "a\\b"},
    SourceOrigin{"kind", "a//b"}, SourceOrigin{"kind", "a/"},      SourceOrigin{"kind", "file name"},
    SourceOrigin{"kind", "a:b"},  SourceOrigin{"kind", "a\nb"},    SourceOrigin{"kind", "a?b"},
  };
  for (const SourceOrigin& origin : badOrigins)
    TEST_ERROR(CT::Content::ValidateSourceOrigin(origin), ErrorCategory::Validation, "content.invalid_origin");

  ContentLimits limits;
  limits.maxOriginKindLength = 4;
  limits.maxOriginLocatorLength = 8;
  TEST_ERROR(CT::Content::ValidateSourceOrigin(SourceOrigin{"kinds", ""}, limits), ErrorCategory::Validation,
             "content.invalid_origin");
  TEST_ERROR(CT::Content::ValidateSourceOrigin(SourceOrigin{"kind", "abcdefghi"}, limits), ErrorCategory::Validation,
             "content.invalid_origin");
  return true;
}

bool TestReferenceShape()
{
  const ContentReference valid{TestM3Support::MakeFamily("synthetic.trait"),
                               TestM3Support::MakeTraitID("demo.ns", "target")};
  TEST_CHECK(valid.StructurallyValid());
  const ContentReference defaultReference;
  TEST_CHECK(!defaultReference.StructurallyValid());
  const ContentReference wrongFamily{TestM3Support::MakeFamily("synthetic.option"),
                                     TestM3Support::MakeTraitID("demo.ns", "target")};
  TEST_CHECK(wrongFamily.StructurallyValid());
  TEST_CHECK(wrongFamily.expectedFamily != valid.expectedFamily);
  TEST_CHECK(wrongFamily.target == valid.target);
  return true;
}

} // namespace

int main()
{
  if (!TestValidIdentityEqualityOrderingAndNamespaceIsolation())
    return 1;
  if (!TestInvalidIdentityDiagnosticsAndBounds())
    return 2;
  if (!TestVersionsConstraintsAndSourceOrigins())
    return 3;
  if (!TestReferenceShape())
    return 4;
  return 0;
}
