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

static_assert(ct::core::is_ascii_lower('a') && ct::core::is_ascii_lower('z'));
static_assert(!ct::core::is_ascii_lower('A') && !ct::core::is_ascii_lower('0'));
static_assert(ct::core::is_ascii_upper('A') && ct::core::is_ascii_upper('Z'));
static_assert(!ct::core::is_ascii_upper('a'));
static_assert(ct::core::is_ascii_digit('0') && ct::core::is_ascii_digit('9'));
static_assert(!ct::core::is_ascii_digit('/') && !ct::core::is_ascii_digit(':'));
static_assert(ct::core::is_ascii_alpha('m') && ct::core::is_ascii_alpha('M'));
static_assert(!ct::core::is_ascii_alpha('_'));
static_assert(ct::core::is_ascii_control('\x00') && ct::core::is_ascii_control('\x1F') &&
              ct::core::is_ascii_control('\x7F'));
static_assert(!ct::core::is_ascii_control(' '));
static_assert(ct::core::is_ascii_printable('a') && ct::core::is_ascii_printable(' '));
static_assert(!ct::core::is_ascii_printable(static_cast<unsigned char>('\x7F')));
static_assert(!ct::core::is_ascii_printable(static_cast<unsigned char>(0x80)));
static_assert(ct::core::fnv1a64("foobar") == 0x85944171F73967E8ULL);
constexpr bool canonical_append_is_constant_evaluable()
{
  std::string value = "prefix:";
  ct::core::append_canonical_text(value, std::string_view("\x01", 1u));
  return value == "prefix:\\x01";
}
static_assert(canonical_append_is_constant_evaluable());
static_assert(ct::content::is_valid_local_token("hero_1"));
static_assert(!ct::content::is_valid_local_token(""));
static_assert(!ct::content::is_valid_local_token("Hero"));
static_assert(!ct::content::is_valid_local_token("1hero"));
static_assert(!ct::content::is_valid_local_token("hero-name"));
static_assert(!ct::content::is_valid_local_token("hero name"));
static_assert(!ct::content::ContentNamespace{}.valid());
static_assert(!ct::content::ContentId{}.valid());

namespace
{

using ct::content::ContentFamily;
using ct::content::ContentId;
using ct::content::ContentLimits;
using ct::content::ContentProfile;
using ct::content::ContentReference;
using ct::content::PackageCatalog;
using ct::content::PackageId;
using ct::content::SourceOrigin;
using ct::core::ErrorCategory;

bool test_core_hash_text_and_checked_add()
{
  TEST_CHECK(ct::core::fnv1a64("") == 0xCBF29CE484222325ULL);
  TEST_CHECK(ct::core::fnv1a64("a") == 0xAF63DC4C8601EC8CULL);
  TEST_CHECK(ct::core::fnv1a64("foobar") == 0x85944171F73967E8ULL);
  TEST_CHECK(ct::core::fnv1a64("\xFF") == 0xAF64724C8602EB6EULL);
  const std::string bytes("\x00\xFF\x80\x7F", 4);
  TEST_CHECK(ct::core::fnv1a64(bytes) == 0xD865F07BF62911EDULL);

  TEST_CHECK(ct::core::hex_u64(0x0123456789ABCDEFULL) == "0123456789ABCDEF");
  TEST_CHECK(ct::core::hex_u64(0x0123456789ABCDEFULL, false) == "0123456789abcdef");
  static_assert(ct::core::hex_digit(0u) == '0');
  static_assert(ct::core::hex_digit(10u) == 'A');
  static_assert(ct::core::hex_digit(15u, false) == 'f');
  ct::core::Fnv1a64 incremental;
  incremental.update("foo");
  incremental.update("");
  incremental.update("bar");
  TEST_CHECK(incremental.value() == ct::core::fnv1a64("foobar"));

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
  ct::core::append_canonical_text(escaped, input);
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
  ct::core::append_canonical_text(escaped, "");
  TEST_CHECK(escaped == expected);

  constexpr std::int64_t minimum = std::numeric_limits<std::int64_t>::min();
  constexpr std::int64_t maximum = std::numeric_limits<std::int64_t>::max();
  std::int64_t result = 0;
  TEST_CHECK(ct::core::checked_add_i64(maximum, 0, result) && result == maximum);
  TEST_CHECK(ct::core::checked_add_i64(minimum, 0, result) && result == minimum);
  TEST_CHECK(ct::core::checked_add_i64(maximum, minimum, result) && result == -1);
  TEST_CHECK(ct::core::checked_add_i64(minimum, maximum, result) && result == -1);
  TEST_CHECK(ct::core::checked_add_i64(-1, 1, result) && result == 0);
  result = 77;
  TEST_CHECK(!ct::core::checked_add_i64(maximum, 1, result) && result == 77);
  TEST_CHECK(!ct::core::checked_add_i64(minimum, -1, result) && result == 77);
  TEST_CHECK(!ct::core::checked_add_i64(maximum, maximum, result) && result == 77);
  TEST_CHECK(!ct::core::checked_add_i64(minimum, minimum, result) && result == 77);
  return true;
}

bool test_diagnostic_excerpt_and_identifiers()
{
  ContentLimits limits;
  ct::content::ContentNamespace name_space;
  TEST_ERROR(ct::content::parse_content_namespace("", name_space), ErrorCategory::validation,
             "content.invalid_namespace");
  TEST_OK(ct::content::parse_content_namespace("a.b_2", name_space));
  TEST_CHECK(name_space.value() == "a.b_2");
  for (const std::string bad : {"Upper", "a..b", ".a", "a.", "a-b", "a.2b", "a b"})
  {
    TEST_ERROR(ct::content::parse_content_namespace(bad, name_space), ErrorCategory::validation,
               "content.invalid_namespace");
  }
  TEST_ERROR(ct::content::parse_content_namespace(std::string(129u, 'a'), name_space), ErrorCategory::validation,
             "content.invalid_namespace");
  TEST_OK(ct::content::parse_content_namespace(std::string(128u, 'a'), name_space));

  std::string excerpt_input(60u, 'a');
  excerpt_input[0] = 'A';
  excerpt_input[1] = '\\';
  excerpt_input[2] = '\n';
  excerpt_input[3] = '\r';
  excerpt_input[4] = '\t';
  excerpt_input[5] = '\x01';
  excerpt_input[6] = '\x7F';
  excerpt_input[7] = static_cast<char>(0x80);
  const ct::core::Status excerpt_status = ct::content::parse_content_namespace(excerpt_input, name_space, limits);
  TEST_ERROR(excerpt_status, ErrorCategory::validation, "content.invalid_namespace");
  std::string expected_excerpt = "A";
  expected_excerpt += "\\x5C";
  expected_excerpt += "\\x0A";
  expected_excerpt += "\\x0D";
  expected_excerpt += "\\x09";
  expected_excerpt += "\\x01";
  expected_excerpt += "\\x7F";
  expected_excerpt += "\\x80";
  expected_excerpt.append(40u, 'a');
  expected_excerpt += "...";
  TEST_CHECK(excerpt_status.diagnostics().front().message.find("'" + expected_excerpt + "'") != std::string::npos);

  std::string exact(48u, 'a');
  exact[0] = 'A';
  ct::core::Status exact_status = ct::content::parse_content_namespace(exact, name_space);
  TEST_ERROR(exact_status, ErrorCategory::validation, "content.invalid_namespace");
  TEST_CHECK(exact_status.diagnostics().front().message.find("'" + exact + "'") != std::string::npos);
  TEST_CHECK(exact_status.diagnostics().front().message.find("...") == std::string::npos);
  std::string over = exact + "a";
  ct::core::Status over_status = ct::content::parse_content_namespace(over, name_space);
  TEST_ERROR(over_status, ErrorCategory::validation, "content.invalid_namespace");
  TEST_CHECK(over_status.diagnostics().front().message.find("'" + exact + "...'") != std::string::npos);

  SourceOrigin origin;
  origin.kind = "converted";
  origin.locator = "dir/file.bin";
  TEST_OK(ct::content::validate_source_origin(origin, limits));
  origin.kind = "converted-";
  TEST_OK(ct::content::validate_source_origin(origin, limits));
  origin.kind = "Converted";
  TEST_ERROR(ct::content::validate_source_origin(origin, limits), ErrorCategory::validation, "content.invalid_origin");
  origin.kind = "converted";
  for (const std::string bad : {"../file", "/abs/path", "dir//file", "dir/./file", "dir\\file", "dir/f@le"})
  {
    origin.locator = bad;
    TEST_ERROR(ct::content::validate_source_origin(origin, limits), ErrorCategory::validation,
               "content.invalid_origin");
  }
  return true;
}

bool test_labels_campaign_and_references()
{
  ContentLimits limits;
  TEST_OK(ct::content::validate_content_label("Label", limits));
  TEST_OK(ct::content::validate_content_label(std::string(128u, 'a'), limits));
  TEST_ERROR(ct::content::validate_content_label("", limits), ErrorCategory::validation, "content.invalid_label");
  TEST_ERROR(ct::content::validate_content_label(std::string(129u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_label");
  const std::string odd_label = "bad\\line\n";
  const ct::core::Status label_status = ct::content::validate_content_label(odd_label, limits);
  TEST_ERROR(label_status, ErrorCategory::validation, "content.invalid_label");
  std::string escaped_label = "bad";
  escaped_label += "\\x5C";
  escaped_label += "line";
  escaped_label += "\\x0A";
  TEST_CHECK(label_status.diagnostics().front().message.find("'" + escaped_label + "'") != std::string::npos);

  TEST_OK(ct::content::validate_content_description("", limits));
  TEST_OK(ct::content::validate_content_description(std::string(512u, 'a'), limits));
  TEST_ERROR(ct::content::validate_content_description(std::string(513u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_description");
  TEST_ERROR(ct::content::validate_content_description("bad\x1Ftext", limits), ErrorCategory::validation,
             "content.invalid_description");

  TEST_OK(ct::content::validate_campaign_input("a0_z", limits));
  TEST_OK(ct::content::validate_campaign_input(std::string(32u, 'a'), limits));
  TEST_ERROR(ct::content::validate_campaign_input("", limits), ErrorCategory::validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(ct::content::validate_campaign_input("A", limits), ErrorCategory::validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(ct::content::validate_campaign_input("a-b", limits), ErrorCategory::validation,
             "content.invalid_campaign_definition");
  TEST_ERROR(ct::content::validate_campaign_input(std::string(33u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_campaign_definition");

  PackageId root;
  TEST_OK(ct::content::parse_package_id("pkg", root));
  ContentFamily bootstrap_family;
  TEST_OK(ct::content::parse_content_family("campaign.bootstrap", bootstrap_family));
  ContentId bootstrap_id;
  TEST_OK(ContentId::parse("test.ns:campaign.bootstrap/bootstrap", bootstrap_id));
  const ContentReference bootstrap{bootstrap_family, bootstrap_id};
  TEST_OK(
    ct::content::validate_campaign_definition_payload("Campaign", "", "valid.profile-1_2", {root}, bootstrap, limits));
  TEST_OK(ct::content::validate_campaign_definition_payload("Campaign", "", std::string(128u, 'a'), {root}, bootstrap,
                                                            limits));
  for (const std::string bad : {"", "Bad", "9bad", "bad/name", "bad name"})
  {
    TEST_ERROR(ct::content::validate_campaign_definition_payload("Campaign", "", bad, {root}, bootstrap, limits),
               ErrorCategory::validation, "content.invalid_profile");
  }
  TEST_ERROR(ct::content::validate_campaign_definition_payload("Campaign", "", std::string(129u, 'a'), {root},
                                                               bootstrap, limits),
             ErrorCategory::validation, "content.invalid_profile");
  const std::string bad_profile = "Bad\nprofile";
  const ct::core::Status profile_status =
    ct::content::validate_campaign_definition_payload("Campaign", "", bad_profile, {root}, bootstrap, limits);
  TEST_ERROR(profile_status, ErrorCategory::validation, "content.invalid_profile");
  TEST_CHECK(profile_status.diagnostics().front().message.find("'Bad\\x0Aprofile'") != std::string::npos);

  PackageCatalog catalog;
  ContentProfile resolution_profile;
  resolution_profile.name = "Bad";
  std::shared_ptr<const ct::content::ResolvedContent> resolved;
  TEST_ERROR(ct::content::resolve_content(catalog, resolution_profile, resolved), ErrorCategory::validation,
             "content.invalid_profile");
  resolution_profile.name = "good";
  const ct::core::Status resolved_status = ct::content::resolve_content(catalog, resolution_profile, resolved);
  TEST_CHECK(resolved_status || resolved_status.diagnostics().front().code != "content.invalid_profile");

  ContentId option_id;
  TEST_OK(ContentId::parse("test.ns:synthetic.option/option", option_id));
  ct::content::SyntheticOptionDefinition option;
  option.id = option_id;
  option.label = "Option";
  TEST_OK(ct::content::validate_new_definition(ct::content::SyntheticDefinition{option}, limits));

  option.trait = ContentReference{};
  ct::core::Status reference_status =
    ct::content::validate_new_definition(ct::content::SyntheticDefinition{option}, limits);
  TEST_ERROR(reference_status, ErrorCategory::validation, "content.invalid_reference");
  TEST_CHECK(reference_status.diagnostics().front().message.find("invalid expected family") != std::string::npos);

  ContentFamily trait_family;
  TEST_OK(ct::content::parse_content_family("synthetic.trait", trait_family));
  ContentReference malformed_target;
  malformed_target.expected_family = trait_family;
  option.trait = malformed_target;
  reference_status = ct::content::validate_new_definition(ct::content::SyntheticDefinition{option}, limits);
  TEST_ERROR(reference_status, ErrorCategory::validation, "content.invalid_reference");
  TEST_CHECK(reference_status.diagnostics().front().message.find("invalid target identity") != std::string::npos);

  ContentId trait_id;
  TEST_OK(ContentId::parse("test.ns:synthetic.trait/trait", trait_id));
  option.trait = ContentReference{trait_family, trait_id};
  TEST_OK(ct::content::validate_new_definition(ct::content::SyntheticDefinition{option}, limits));
  return true;
}

bool test_script_tokens_and_paths()
{
  ContentLimits limits;
  TEST_OK(ct::content::validate_script_source_path("dir/file.luau", limits));
  const std::string boundary_path = std::string(251u, 'a') + ".luau";
  TEST_CHECK(boundary_path.size() == 256u);
  TEST_OK(ct::content::validate_script_source_path(boundary_path, limits));
  TEST_ERROR(ct::content::validate_script_source_path(std::string(252u, 'a') + ".luau", limits),
             ErrorCategory::validation, "content.invalid_script_source");
  TEST_ERROR(ct::content::validate_script_source_path("dir/file.txt", limits), ErrorCategory::validation,
             "content.invalid_script_source");
  const ct::core::Status unsafe_status = ct::content::validate_script_source_path("dir/../file.luau", limits);
  TEST_ERROR(unsafe_status, ErrorCategory::validation, "content.invalid_script_source");
  TEST_CHECK(unsafe_status.diagnostics().front().message.find("unsafe component") != std::string::npos);
  const ct::core::Status disallowed_status = ct::content::validate_script_source_path("dir/f@le.luau", limits);
  TEST_ERROR(disallowed_status, ErrorCategory::validation, "content.invalid_script_source");
  TEST_CHECK(disallowed_status.diagnostics().front().message.find("disallowed character") != std::string::npos);
  TEST_ERROR(ct::content::validate_script_source_path("dir//file.luau", limits), ErrorCategory::validation,
             "content.invalid_script_source");
  TEST_ERROR(ct::content::validate_script_source_path("/file.luau", limits), ErrorCategory::validation,
             "content.invalid_script_source");
  const ct::core::Status control_path = ct::content::validate_script_source_path(
    "dir/\x01"
    "file.luau",
    limits);
  TEST_ERROR(control_path, ErrorCategory::validation, "content.invalid_script_source");
  TEST_CHECK(control_path.diagnostics().front().message.find("dir/?file.luau") != std::string::npos);

  TEST_OK(ct::content::validate_script_entry("Main.tick_0", limits));
  TEST_OK(ct::content::validate_script_entry(std::string(128u, 'a'), limits));
  TEST_ERROR(ct::content::validate_script_entry(std::string(129u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_script_entry");
  for (const std::string bad : {"", ".main", "main.", "main..tick", "0tick", "main.tick-0"})
  {
    TEST_ERROR(ct::content::validate_script_entry(bad, limits), ErrorCategory::validation,
               "content.invalid_script_entry");
  }

  TEST_OK(ct::content::validate_capability_token("state.read", limits));
  TEST_OK(ct::content::validate_capability_token(std::string(64u, 'a'), limits));
  TEST_ERROR(ct::content::validate_capability_token(std::string(65u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_capability_token");
  for (const std::string bad : {"", "State.read", "state..read", "state_read.1bad", "state-read"})
  {
    TEST_ERROR(ct::content::validate_capability_token(bad, limits), ErrorCategory::validation,
               "content.invalid_capability_token");
  }
  const ct::core::Status capability_status = ct::content::validate_capability_token("bad\x01", limits);
  TEST_ERROR(capability_status, ErrorCategory::validation, "content.invalid_capability_token");
  TEST_CHECK(capability_status.diagnostics().front().message.find("'bad?'") != std::string::npos);
  TEST_CHECK(capability_status.diagnostics().front().message.find("\\x01") == std::string::npos);

  TEST_OK(ct::content::validate_event_trigger("tick_started", limits));
  TEST_OK(ct::content::validate_event_trigger(std::string(64u, 'a'), limits));
  TEST_ERROR(ct::content::validate_event_trigger(std::string(65u, 'a'), limits), ErrorCategory::validation,
             "content.invalid_event_trigger");
  TEST_ERROR(ct::content::validate_event_trigger("", limits), ErrorCategory::validation,
             "content.invalid_event_trigger");
  const ct::core::Status trigger_start_status = ct::content::validate_event_trigger("Tick", limits);
  TEST_ERROR(trigger_start_status, ErrorCategory::validation, "content.invalid_event_trigger");
  TEST_CHECK(trigger_start_status.diagnostics().front().message.find("lowercase ASCII letter") != std::string::npos);
  const ct::core::Status trigger_char_status = ct::content::validate_event_trigger("tick-x", limits);
  TEST_ERROR(trigger_char_status, ErrorCategory::validation, "content.invalid_event_trigger");
  TEST_CHECK(trigger_char_status.diagnostics().front().message.find("disallowed character") != std::string::npos);
  return true;
}

} // namespace

int main()
{
  if (!test_core_hash_text_and_checked_add())
    return 1;
  if (!test_diagnostic_excerpt_and_identifiers())
    return 2;
  if (!test_labels_campaign_and_references())
    return 3;
  if (!test_script_tokens_and_paths())
    return 4;
  return 0;
}
