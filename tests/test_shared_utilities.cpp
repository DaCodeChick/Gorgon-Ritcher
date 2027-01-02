#include "test_m3_common.hpp"

#include <ct/content/campaign_definition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content/resolver.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/ascii.hpp>
#include <ct/core/fixed_width.hpp>
#include <ct/core/hash.hpp>
#include <ct/core/text.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

static_assert(CT::Core::IsAsciiLower('a') && CT::Core::IsAsciiLower('z'));
static_assert(!CT::Core::IsAsciiLower('A') && !CT::Core::IsAsciiLower('0'));
static_assert(CT::Core::IsAsciiUpper('A') && CT::Core::IsAsciiUpper('Z'));
static_assert(!CT::Core::IsAsciiUpper('a'));
static_assert(CT::Core::IsAsciiDigit('0') && CT::Core::IsAsciiDigit('9'));
static_assert(!CT::Core::IsAsciiDigit('/') && !CT::Core::IsAsciiDigit(':'));
static_assert(CT::Core::IsAsciiAlpha('m') && CT::Core::IsAsciiAlpha('M'));
static_assert(!CT::Core::IsAsciiAlpha('_'));
static_assert(CT::Core::IsAsciiControl('\x00') && CT::Core::IsAsciiControl('\x1F') && CT::Core::IsAsciiControl('\x7F'));
static_assert(!CT::Core::IsAsciiControl(' '));
static_assert(CT::Core::IsAsciiPrintable('a') && CT::Core::IsAsciiPrintable(' '));
static_assert(!CT::Core::IsAsciiPrintable(static_cast<unsigned char>('\x7F')));
static_assert(!CT::Core::IsAsciiPrintable(static_cast<unsigned char>(0x80)));
static_assert(CT::Core::FNV1a64("foobar") == 0x85944171F73967E8ULL);
constexpr bool CanonicalAppendIsConstantEvaluable()
{
  std::string value = "prefix:";
  CT::Core::AppendCanonicalText(value, std::string_view("\x01", 1u));
  return value == "prefix:\\x01";
}
static_assert(CanonicalAppendIsConstantEvaluable());
static_assert(CT::Content::IsValidLocalToken("hero_1"));
static_assert(!CT::Content::IsValidLocalToken(""));
static_assert(!CT::Content::IsValidLocalToken("Hero"));
static_assert(!CT::Content::IsValidLocalToken("1hero"));
static_assert(!CT::Content::IsValidLocalToken("hero-name"));
static_assert(!CT::Content::IsValidLocalToken("hero name"));
static_assert(!CT::Content::ContentNamespace{}.Valid());
static_assert(!CT::Content::ContentID{}.Valid());

namespace
{

using CT::Content::ContentFamily;
using CT::Content::ContentID;
using CT::Content::ContentLimits;
using CT::Content::ContentProfile;
using CT::Content::ContentReference;
using CT::Content::PackageCatalog;
using CT::Content::PackageID;
using CT::Content::SourceOrigin;
using CT::Core::ErrorCategory;

bool TestCoreHashTextAndCheckedAdd()
{
  TEST_CHECK(CT::Core::FNV1a64("") == 0xCBF29CE484222325ULL);
  TEST_CHECK(CT::Core::FNV1a64("a") == 0xAF63DC4C8601EC8CULL);
  TEST_CHECK(CT::Core::FNV1a64("foobar") == 0x85944171F73967E8ULL);
  TEST_CHECK(CT::Core::FNV1a64("\xFF") == 0xAF64724C8602EB6EULL);
  const std::string bytes("\x00\xFF\x80\x7F", 4);
  TEST_CHECK(CT::Core::FNV1a64(bytes) == 0xD865F07BF62911EDULL);

  TEST_CHECK(CT::Core::HexU64(0x0123456789ABCDEFULL) == "0123456789ABCDEF");
  TEST_CHECK(CT::Core::HexU64(0x0123456789ABCDEFULL, false) == "0123456789abcdef");
  static_assert(CT::Core::HexDigit(0u) == '0');
  static_assert(CT::Core::HexDigit(10u) == 'A');
  static_assert(CT::Core::HexDigit(15u, false) == 'f');
  CT::Core::FNV1a64Hasher incremental;
  incremental.Update("foo");
  incremental.Update("");
  incremental.Update("bar");
  TEST_CHECK(incremental.Value() == CT::Core::FNV1a64("foobar"));

  std::string escaped = "prefix:";
  std::string input = "plain ~";
  input.push_back('\\');
  input.push_back('\n');
  input.push_back('\r');
  input.push_back('\t');
  input.push_back('\x00');
  input.push_back('\x01');
  input.push_back('\x1F');
  input.push_back('\x7F');
  input.push_back(static_cast<char>(0x80));
  input.push_back(static_cast<char>(0xC3));
  input.push_back(static_cast<char>(0xA9));
  CT::Core::AppendCanonicalText(escaped, input);
  std::string expected = "prefix:plain ~";
  expected += "\\\\";
  expected += "\\n";
  expected += "\\r";
  expected += "\\t";
  expected += "\\x00";
  expected += "\\x01";
  expected += "\\x1F";
  expected += "\\x7F";
  expected.push_back(static_cast<char>(0x80));
  expected.push_back(static_cast<char>(0xC3));
  expected.push_back(static_cast<char>(0xA9));
  TEST_CHECK(escaped == expected);
  CT::Core::AppendCanonicalText(escaped, "");
  TEST_CHECK(escaped == expected);

  constexpr std::int64_t Minimum = std::numeric_limits<std::int64_t>::min();
  constexpr std::int64_t Maximum = std::numeric_limits<std::int64_t>::max();
  std::int64_t result = 0;
  TEST_CHECK(CT::Core::CheckedAddI64(Maximum, 0, result) && result == Maximum);
  TEST_CHECK(CT::Core::CheckedAddI64(Minimum, 0, result) && result == Minimum);
  TEST_CHECK(CT::Core::CheckedAddI64(Maximum, Minimum, result) && result == -1);
  TEST_CHECK(CT::Core::CheckedAddI64(Minimum, Maximum, result) && result == -1);
  TEST_CHECK(CT::Core::CheckedAddI64(-1, 1, result) && result == 0);
  result = 77;
  TEST_CHECK(!CT::Core::CheckedAddI64(Maximum, 1, result) && result == 77);
  TEST_CHECK(!CT::Core::CheckedAddI64(Minimum, -1, result) && result == 77);
  TEST_CHECK(!CT::Core::CheckedAddI64(Maximum, Maximum, result) && result == 77);
  TEST_CHECK(!CT::Core::CheckedAddI64(Minimum, Minimum, result) && result == 77);
  return true;
}

bool TestDiagnosticExcerptAndIdentifiers()
{
  ContentLimits limits;
  CT::Content::ContentNamespace nameSpace;
  TEST_ERROR(CT::Content::ParseContentNamespace("", nameSpace), ErrorCategory::Validation, "content.invalid_namespace");
  TEST_OK(CT::Content::ParseContentNamespace("a.b_2", nameSpace));
  TEST_CHECK(nameSpace.Value() == "a.b_2");
  for (const std::string bad : {"Upper", "a..b", ".a", "a.", "a-b", "a.2b", "a b"})
  {
    TEST_ERROR(CT::Content::ParseContentNamespace(bad, nameSpace), ErrorCategory::Validation,
               "content.invalid_namespace");
  }
  TEST_ERROR(CT::Content::ParseContentNamespace(std::string(129u, 'a'), nameSpace), ErrorCategory::Validation,
             "content.invalid_namespace");
  TEST_OK(CT::Content::ParseContentNamespace(std::string(128u, 'a'), nameSpace));

  std::string excerptInput(60u, 'a');
  excerptInput[0] = 'A';
  excerptInput[1] = '\\';
  excerptInput[2] = '\n';
  excerptInput[3] = '\r';
  excerptInput[4] = '\t';
  excerptInput[5] = '\x01';
  excerptInput[6] = '\x7F';
  excerptInput[7] = static_cast<char>(0x80);
  const CT::Core::Status excerptStatus = CT::Content::ParseContentNamespace(excerptInput, nameSpace, limits);
  TEST_ERROR(excerptStatus, ErrorCategory::Validation, "content.invalid_namespace");
  std::string expectedExcerpt = "A";
  expectedExcerpt += "\\x5C";
  expectedExcerpt += "\\x0A";
  expectedExcerpt += "\\x0D";
  expectedExcerpt += "\\x09";
  expectedExcerpt += "\\x01";
  expectedExcerpt += "\\x7F";
  expectedExcerpt += "\\x80";
  expectedExcerpt.append(40u, 'a');
  expectedExcerpt += "...";
  TEST_CHECK(excerptStatus.Diagnostics().front().message.find("'" + expectedExcerpt + "'") != std::string::npos);

  std::string exact(48u, 'a');
  exact[0] = 'A';
  CT::Core::Status exactStatus = CT::Content::ParseContentNamespace(exact, nameSpace);
  TEST_ERROR(exactStatus, ErrorCategory::Validation, "content.invalid_namespace");
  TEST_CHECK(exactStatus.Diagnostics().front().message.find("'" + exact + "'") != std::string::npos);
  TEST_CHECK(exactStatus.Diagnostics().front().message.find("...") == std::string::npos);
  std::string over = exact + "a";
  CT::Core::Status overStatus = CT::Content::ParseContentNamespace(over, nameSpace);
  TEST_ERROR(overStatus, ErrorCategory::Validation, "content.invalid_namespace");
  TEST_CHECK(overStatus.Diagnostics().front().message.find("'" + exact + "...'") != std::string::npos);

  SourceOrigin origin;
  origin.kind = "converted";
  origin.locator = "dir/file.bin";
  TEST_OK(CT::Content::ValidateSourceOrigin(origin, limits));
  origin.kind = "converted-";
  TEST_OK(CT::Content::ValidateSourceOrigin(origin, limits));
  origin.kind = "Converted";
  TEST_ERROR(CT::Content::ValidateSourceOrigin(origin, limits), ErrorCategory::Validation, "content.invalid_origin");
  origin.kind = "converted";
  for (const std::string bad : {"../file", "/abs/path", "dir//file", "dir/./file", "dir\\file", "dir/f@le"})
  {
    origin.locator = bad;
    TEST_ERROR(CT::Content::ValidateSourceOrigin(origin, limits), ErrorCategory::Validation, "content.invalid_origin");
  }
  return true;
}

bool TestLabelsCampaignAndReferences()
{
  ContentLimits limits;
  TEST_OK(CT::Content::ValidateContentLabel("Label", limits));
  TEST_OK(CT::Content::ValidateContentLabel(std::string(128u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateContentLabel("", limits), ErrorCategory::Validation, "content.invalid_label");
  TEST_ERROR(CT::Content::ValidateContentLabel(std::string(129u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_label");
  const std::string oddLabel = "bad\\line\n";
  const CT::Core::Status labelStatus = CT::Content::ValidateContentLabel(oddLabel, limits);
  TEST_ERROR(labelStatus, ErrorCategory::Validation, "content.invalid_label");
  std::string escapedLabel = "bad";
  escapedLabel += "\\x5C";
  escapedLabel += "line";
  escapedLabel += "\\x0A";
  TEST_CHECK(labelStatus.Diagnostics().front().message.find("'" + escapedLabel + "'") != std::string::npos);

  TEST_OK(CT::Content::ValidateContentDescription("", limits));
  TEST_OK(CT::Content::ValidateContentDescription(std::string(512u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateContentDescription(std::string(513u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_description");
  TEST_ERROR(CT::Content::ValidateContentDescription("bad\x1Ftext", limits), ErrorCategory::Validation,
             "content.invalid_description");

  TEST_OK(CT::Content::ValidateCampaignInput("a0_z", limits));
  TEST_OK(CT::Content::ValidateCampaignInput(std::string(32u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateCampaignInput("", limits), ErrorCategory::Validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(CT::Content::ValidateCampaignInput("A", limits), ErrorCategory::Validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(CT::Content::ValidateCampaignInput("a-b", limits), ErrorCategory::Validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(CT::Content::ValidateCampaignInput(std::string(33u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_campaign_definition");

  PackageID root;
  TEST_OK(CT::Content::ParsePackageID("pkg", root));
  ContentFamily bootstrapFamily;
  TEST_OK(CT::Content::ParseContentFamily("campaign.bootstrap", bootstrapFamily));
  ContentID bootstrapID;
  TEST_OK(ContentID::Parse("test.ns:campaign.bootstrap/bootstrap", bootstrapID));
  const ContentReference bootstrap{bootstrapFamily, bootstrapID};
  TEST_OK(
    CT::Content::ValidateCampaignDefinitionPayload("Campaign", "", "valid.profile-1_2", {root}, bootstrap, limits));
  TEST_OK(
    CT::Content::ValidateCampaignDefinitionPayload("Campaign", "", std::string(128u, 'a'), {root}, bootstrap, limits));
  for (const std::string bad : {"", "Bad", "9bad", "bad/name", "bad name"})
  {
    TEST_ERROR(CT::Content::ValidateCampaignDefinitionPayload("Campaign", "", bad, {root}, bootstrap, limits),
               ErrorCategory::Validation, "content.invalid_profile");
  }
  TEST_ERROR(
    CT::Content::ValidateCampaignDefinitionPayload("Campaign", "", std::string(129u, 'a'), {root}, bootstrap, limits),
    ErrorCategory::Validation, "content.invalid_profile");
  const std::string badProfile = "Bad\nprofile";
  const CT::Core::Status profileStatus =
    CT::Content::ValidateCampaignDefinitionPayload("Campaign", "", badProfile, {root}, bootstrap, limits);
  TEST_ERROR(profileStatus, ErrorCategory::Validation, "content.invalid_profile");
  TEST_CHECK(profileStatus.Diagnostics().front().message.find("'Bad\\x0Aprofile'") != std::string::npos);

  PackageCatalog catalog;
  ContentProfile resolutionProfile;
  resolutionProfile.name = "Bad";
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  TEST_ERROR(CT::Content::ResolveContent(catalog, resolutionProfile, resolved), ErrorCategory::Validation,
             "content.invalid_profile");
  resolutionProfile.name = "good";
  const CT::Core::Status resolvedStatus = CT::Content::ResolveContent(catalog, resolutionProfile, resolved);
  TEST_CHECK(resolvedStatus || resolvedStatus.Diagnostics().front().code != "content.invalid_profile");

  ContentID optionID;
  TEST_OK(ContentID::Parse("test.ns:synthetic.option/option", optionID));
  CT::Content::SyntheticOptionDefinition option;
  option.id = optionID;
  option.label = "Option";
  TEST_OK(CT::Content::ValidateNewDefinition(CT::Content::SyntheticDefinition{option}, limits));

  option.trait = ContentReference{};
  CT::Core::Status referenceStatus =
    CT::Content::ValidateNewDefinition(CT::Content::SyntheticDefinition{option}, limits);
  TEST_ERROR(referenceStatus, ErrorCategory::Validation, "content.invalid_reference");
  TEST_CHECK(referenceStatus.Diagnostics().front().message.find("invalid expected family") != std::string::npos);

  ContentFamily traitFamily;
  TEST_OK(CT::Content::ParseContentFamily("synthetic.trait", traitFamily));
  ContentReference malformedTarget;
  malformedTarget.expectedFamily = traitFamily;
  option.trait = malformedTarget;
  referenceStatus = CT::Content::ValidateNewDefinition(CT::Content::SyntheticDefinition{option}, limits);
  TEST_ERROR(referenceStatus, ErrorCategory::Validation, "content.invalid_reference");
  TEST_CHECK(referenceStatus.Diagnostics().front().message.find("invalid target identity") != std::string::npos);

  ContentID traitID;
  TEST_OK(ContentID::Parse("test.ns:synthetic.trait/trait", traitID));
  option.trait = ContentReference{traitFamily, traitID};
  TEST_OK(CT::Content::ValidateNewDefinition(CT::Content::SyntheticDefinition{option}, limits));
  return true;
}

bool TestScriptTokensAndPaths()
{
  ContentLimits limits;
  TEST_OK(CT::Content::ValidateScriptSourcePath("dir/file.luau", limits));
  const std::string boundaryPath = std::string(251u, 'a') + ".luau";
  TEST_CHECK(boundaryPath.size() == 256u);
  TEST_OK(CT::Content::ValidateScriptSourcePath(boundaryPath, limits));
  TEST_ERROR(CT::Content::ValidateScriptSourcePath(std::string(252u, 'a') + ".luau", limits), ErrorCategory::Validation,
             "content.invalid_script_source");
  TEST_ERROR(CT::Content::ValidateScriptSourcePath("dir/file.txt", limits), ErrorCategory::Validation,
             "content.invalid_script_source");
  const CT::Core::Status unsafeStatus = CT::Content::ValidateScriptSourcePath("dir/../file.luau", limits);
  TEST_ERROR(unsafeStatus, ErrorCategory::Validation, "content.invalid_script_source");
  TEST_CHECK(unsafeStatus.Diagnostics().front().message.find("unsafe component") != std::string::npos);
  const CT::Core::Status disallowedStatus = CT::Content::ValidateScriptSourcePath("dir/f@le.luau", limits);
  TEST_ERROR(disallowedStatus, ErrorCategory::Validation, "content.invalid_script_source");
  TEST_CHECK(disallowedStatus.Diagnostics().front().message.find("disallowed character") != std::string::npos);
  TEST_ERROR(CT::Content::ValidateScriptSourcePath("dir//file.luau", limits), ErrorCategory::Validation,
             "content.invalid_script_source");
  TEST_ERROR(CT::Content::ValidateScriptSourcePath("/file.luau", limits), ErrorCategory::Validation,
             "content.invalid_script_source");
  const CT::Core::Status controlPath = CT::Content::ValidateScriptSourcePath(
    "dir/\x01"
    "file.luau",
    limits);
  TEST_ERROR(controlPath, ErrorCategory::Validation, "content.invalid_script_source");
  TEST_CHECK(controlPath.Diagnostics().front().message.find("dir/?file.luau") != std::string::npos);

  TEST_OK(CT::Content::ValidateScriptEntry("Main.tick_0", limits));
  TEST_OK(CT::Content::ValidateScriptEntry(std::string(128u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateScriptEntry(std::string(129u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_script_entry");
  for (const std::string bad : {"", ".main", "main.", "main..tick", "0tick", "main.tick-0"})
  {
    TEST_ERROR(CT::Content::ValidateScriptEntry(bad, limits), ErrorCategory::Validation,
               "content.invalid_script_entry");
  }

  TEST_OK(CT::Content::ValidateCapabilityToken("state.read", limits));
  TEST_OK(CT::Content::ValidateCapabilityToken(std::string(64u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateCapabilityToken(std::string(65u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_capability_token");
  for (const std::string bad : {"", "State.read", "state..read", "state_read.1bad", "state-read"})
  {
    TEST_ERROR(CT::Content::ValidateCapabilityToken(bad, limits), ErrorCategory::Validation,
               "content.invalid_capability_token");
  }
  const CT::Core::Status capabilityStatus = CT::Content::ValidateCapabilityToken("bad\x01", limits);
  TEST_ERROR(capabilityStatus, ErrorCategory::Validation, "content.invalid_capability_token");
  TEST_CHECK(capabilityStatus.Diagnostics().front().message.find("'bad?'") != std::string::npos);
  TEST_CHECK(capabilityStatus.Diagnostics().front().message.find("\\x01") == std::string::npos);

  TEST_OK(CT::Content::ValidateEventTrigger("tick_started", limits));
  TEST_OK(CT::Content::ValidateEventTrigger(std::string(64u, 'a'), limits));
  TEST_ERROR(CT::Content::ValidateEventTrigger(std::string(65u, 'a'), limits), ErrorCategory::Validation,
             "content.invalid_event_trigger");
  TEST_ERROR(CT::Content::ValidateEventTrigger("", limits), ErrorCategory::Validation, "content.invalid_event_trigger");
  const CT::Core::Status triggerStartStatus = CT::Content::ValidateEventTrigger("Tick", limits);
  TEST_ERROR(triggerStartStatus, ErrorCategory::Validation, "content.invalid_event_trigger");
  TEST_CHECK(triggerStartStatus.Diagnostics().front().message.find("lowercase ASCII letter") != std::string::npos);
  const CT::Core::Status triggerCharStatus = CT::Content::ValidateEventTrigger("tick-x", limits);
  TEST_ERROR(triggerCharStatus, ErrorCategory::Validation, "content.invalid_event_trigger");
  TEST_CHECK(triggerCharStatus.Diagnostics().front().message.find("disallowed character") != std::string::npos);
  return true;
}

} // namespace

int main()
{
  if (!TestCoreHashTextAndCheckedAdd())
    return 1;
  if (!TestDiagnosticExcerptAndIdentifiers())
    return 2;
  if (!TestLabelsCampaignAndReferences())
    return 3;
  if (!TestScriptTokensAndPaths())
    return 4;
  return 0;
}
